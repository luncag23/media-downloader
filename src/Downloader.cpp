#include "Downloader.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

namespace {

    constexpr auto kEncoderSettingKey = "perf/h264Encoder";
    constexpr auto kEncoderFfmpegKey = "perf/h264EncoderFfmpegKey";
    constexpr auto kInfoSep = "<<<MD_SEP>>>";

    QString findExecutable(const QString& exeName)
    {
        const QString appDir = QCoreApplication::applicationDirPath();
        const QStringList candidates = {
            appDir + QLatin1String("/bin/") + exeName,
            appDir + QLatin1Char('/') + exeName,
            Downloader::appDataBinDir() + QLatin1Char('/') + exeName
        };

        for (const QString& path : candidates) {
            if (QFileInfo::exists(path)) {
                return QDir::toNativeSeparators(path);
            }
        }

        const QString fromPath = QStandardPaths::findExecutable(exeName);
        return fromPath.isEmpty() ? QString() : QDir::toNativeSeparators(fromPath);
    }

    QProcessEnvironment utf8Environment()
    {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
        env.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
        return env;
    }

    QString cleanYtDlpField(const QString& value)
    {
        const QString trimmed = value.trimmed();
        return (trimmed == QLatin1String("NA") || trimmed == QLatin1String("None")) ? QString() : trimmed;
    }

    void removeCutTempInDir(const QString& dirPath, const QStringList& patterns)
    {
        if (dirPath.isEmpty() || !QDir(dirPath).exists()) {
            return;
        }
        QDir dir(dirPath);
        const QStringList leftovers = dir.entryList(patterns, QDir::Files | QDir::Hidden);
        for (const QString& file : leftovers) {
            dir.remove(file);
        }
    }

} // namespace

Downloader::Downloader(QObject* parent)
    : QObject(parent)
{
}

Downloader::~Downloader()
{
    cancel();
}

QString Downloader::appDataBinDir()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return base + QStringLiteral("/bin");
}

QString Downloader::findYtDlp()
{
#ifdef Q_OS_WIN
    return findExecutable(QStringLiteral("yt-dlp.exe"));
#else
    return findExecutable(QStringLiteral("yt-dlp"));
#endif
}

QString Downloader::findFfmpeg()
{
#ifdef Q_OS_WIN
    return findExecutable(QStringLiteral("ffmpeg.exe"));
#else
    return findExecutable(QStringLiteral("ffmpeg"));
#endif
}

bool Downloader::toolsReady()
{
    return !findYtDlp().isEmpty() && !findFfmpeg().isEmpty();
}

void Downloader::cleanupTempFiles(const QString& extraDir)
{
    removeCutTempInDir(QDir::tempPath(), { QStringLiteral("md_cut_source.*"), QStringLiteral(".md_cut_source.*") });
    if (!extraDir.isEmpty()) {
        removeCutTempInDir(extraDir, { QStringLiteral(".md_cut_source.*") });
    }
}

bool Downloader::isBusy() const
{
    return m_stage != Stage::Idle;
}

void Downloader::cancel()
{
    m_cancelled = true;
    if (m_process) {
        m_process->disconnect(this);
        if (m_process->state() != QProcess::NotRunning) {
            m_process->kill();
            m_process->waitForFinished(1500);
        }
        m_process->deleteLater();
        m_process = nullptr;
    }
    if (!m_cutSourcePath.isEmpty()) {
        QFile::remove(m_cutSourcePath);
        m_cutSourcePath.clear();
    }
    cleanupTempFiles(m_opts.outputDir);
    m_stage = Stage::Idle;
}

QStringList Downloader::commonYtDlpArgs(const QString& cookiesPath)
{
    QStringList args = {
        QStringLiteral("--encoding"), QStringLiteral("utf-8"),
        QStringLiteral("--force-ipv4"),
        QStringLiteral("--concurrent-fragments"), QStringLiteral("2"),
        QStringLiteral("--retries"), QStringLiteral("10"),
        QStringLiteral("--fragment-retries"), QStringLiteral("10"),
        QStringLiteral("--retry-sleep"), QStringLiteral("http:2"),
        QStringLiteral("--no-warnings")
    };

    const QString ffmpeg = findFfmpeg();
    if (!ffmpeg.isEmpty()) {
        args << QStringLiteral("--ffmpeg-location") << QFileInfo(ffmpeg).absolutePath();
    }

    if (!cookiesPath.trimmed().isEmpty() && QFileInfo::exists(cookiesPath.trimmed())) {
        args << QStringLiteral("--cookies") << cookiesPath.trimmed();
    }

    return args;
}

QString Downloader::mp4FormatSelector(const QString& quality)
{
    // Preferăm direct H.264 (avc1) + AAC (mp4a) pentru a evita recodarea lentă de AV1/VP9 pe PC-uri slabe.
    if (quality != QLatin1String("best")) {
        return QStringLiteral(
            "bv*[height<=%1][vcodec^=avc1][ext=mp4]+ba[acodec^=mp4a][ext=m4a]/"
            "bv*[height<=%1][vcodec^=avc1]+ba[ext=m4a]/"
            "bv*[height<=%1][ext=mp4]+ba[ext=m4a]/"
            "bv*[height<=%1]+ba/b[height<=%1]/b").arg(quality);
    }
    return QStringLiteral(
        "bv*[vcodec^=avc1][ext=mp4]+ba[acodec^=mp4a][ext=m4a]/"
        "bv*[vcodec^=avc1]+ba[ext=m4a]/"
        "bv*[ext=mp4]+ba[ext=m4a]/"
        "b[ext=mp4]/bv*+ba/b");
}

QString Downloader::sanitizeFileName(const QString& name)
{
    QString clean = name.trimmed();
    static const QRegularExpression badChars(QStringLiteral(R"([<>:"/\\|?*\x00-\x1F])"));
    clean.replace(badChars, QStringLiteral(" "));
    static const QRegularExpression multiSpace(QStringLiteral(R"(\s+)"));
    clean.replace(multiSpace, QStringLiteral(" "));
    clean = clean.trimmed();
    while (clean.endsWith(QLatin1Char('.'))) {
        clean.chop(1);
    }
    if (clean.isEmpty()) {
        clean = QStringLiteral("media");
    }
    if (clean.size() > 140) {
        clean = clean.left(140).trimmed();
    }
    return clean;
}

QString Downloader::formatTimeTag(const QString& time)
{
    QString t = time.trimmed();
    t.replace(QLatin1Char(':'), QLatin1Char('-'));
    t.replace(QLatin1Char(' '), QLatin1Char('_'));
    return t;
}

QString Downloader::formatDuration(int totalSeconds)
{
    if (totalSeconds <= 0) {
        return QString();
    }
    const int h = totalSeconds / 3600;
    const int m = (totalSeconds % 3600) / 60;
    const int s = totalSeconds % 60;
    if (h > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(h)
            .arg(m, 2, 10, QLatin1Char('0'))
            .arg(s, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(m)
        .arg(s, 2, 10, QLatin1Char('0'));
}

QString Downloader::friendlyError(const QString& raw)
{
    const QString lower = raw.toLower();
    if (lower.contains(QStringLiteral("ffmpeg")) &&
        (lower.contains(QStringLiteral("not found")) || lower.contains(QStringLiteral("not installed")))) {
        return QStringLiteral("FFmpeg lipsește. Apasă „Instalează automat” din bara de sus.");
    }
    if (lower.contains(QStringLiteral("403")) || lower.contains(QStringLiteral("forbidden"))) {
        return QStringLiteral("Serverul a refuzat cererea (Eroare 403). Încearcă din nou sau folosește cookies.txt.");
    }
    if (lower.contains(QStringLiteral("sign in to confirm")) || lower.contains(QStringLiteral("cookies"))) {
        return QStringLiteral("Site-ul cere autentificare. Adaugă un fișier cookies.txt opțional.");
    }
    if (lower.contains(QStringLiteral("private video"))) {
        return QStringLiteral("Videoclipul este privat sau restricționat.");
    }
    if (lower.contains(QStringLiteral("unsupported url"))) {
        return QStringLiteral("Link-ul nu este suportat.");
    }
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) {
        return QStringLiteral("Operația a eșuat.");
    }
    const QStringList lines = trimmed.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
        if (it->contains(QStringLiteral("ERROR"), Qt::CaseInsensitive)) {
            return it->trimmed();
        }
    }
    return lines.last().trimmed();
}

QString Downloader::ffmpegCacheKey() const
{
    const QString ffmpeg = findFfmpeg();
    if (ffmpeg.isEmpty()) {
        return QString();
    }
    const QFileInfo fi(ffmpeg);
    return QStringLiteral("%1|%2|%3")
        .arg(fi.absoluteFilePath())
        .arg(fi.size())
        .arg(fi.lastModified().toSecsSinceEpoch());
}

QString Downloader::loadCachedEncoder() const
{
    if (!m_cachedEncoder.isEmpty()) {
        return m_cachedEncoder;
    }
    const QString key = ffmpegCacheKey();
    if (key.isEmpty()) {
        return QString();
    }
    QSettings settings;
    if (settings.value(kEncoderFfmpegKey).toString() == key) {
        return settings.value(kEncoderSettingKey).toString();
    }
    return QString();
}

void Downloader::saveCachedEncoder(const QString& encoder)
{
    m_cachedEncoder = encoder;
    const QString key = ffmpegCacheKey();
    if (!key.isEmpty()) {
        QSettings settings;
        settings.setValue(kEncoderFfmpegKey, key);
        settings.setValue(kEncoderSettingKey, encoder);
    }
}

void Downloader::installTools()
{
    if (isBusy()) {
        return;
    }
    m_cancelled = false;
    QDir().mkpath(appDataBinDir());
    m_installStep = 0;
    startNextInstallStep();
}

void Downloader::startNextInstallStep()
{
    const QString binDir = appDataBinDir();

    if (m_installStep == 0) {
        m_installStep = 1;
        if (findYtDlp().isEmpty()) {
            emit toolsInstallProgress(QStringLiteral("Se descarcă yt-dlp.exe..."));
            const QString outPath = binDir + QStringLiteral("/yt-dlp.exe");
            runProcess(QStringLiteral("curl.exe"), {
                QStringLiteral("-L"), QStringLiteral("--fail"),
                QStringLiteral("--retry"), QStringLiteral("3"),
                QStringLiteral("-o"), QDir::toNativeSeparators(outPath),
                QStringLiteral("https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe")
                }, Stage::InstallingTools);
            return;
        }
    }

    if (m_installStep == 1) {
        m_installStep = 2;
        if (findFfmpeg().isEmpty()) {
            emit toolsInstallProgress(QStringLiteral("Se descarcă arhiva FFmpeg..."));
            const QString zipPath = QDir::tempPath() + QStringLiteral("/md_ffmpeg.zip");
            runProcess(QStringLiteral("curl.exe"), {
                QStringLiteral("-L"), QStringLiteral("--fail"),
                QStringLiteral("--retry"), QStringLiteral("3"),
                QStringLiteral("-o"), QDir::toNativeSeparators(zipPath),
                QStringLiteral("https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip")
                }, Stage::InstallingTools);
            return;
        }
    }

    if (m_installStep == 2) {
        m_installStep = 3;
        const QString zipPath = QDir::tempPath() + QStringLiteral("/md_ffmpeg.zip");
        if (QFileInfo::exists(zipPath) && findFfmpeg().isEmpty()) {
            emit toolsInstallProgress(QStringLiteral("Se extrage ffmpeg.exe..."));
            const QString extractDir = QDir::tempPath() + QStringLiteral("/md_ffmpeg_extract");
            QDir(extractDir).removeRecursively();
            QDir().mkpath(extractDir);
            runProcess(QStringLiteral("tar.exe"), {
                QStringLiteral("-xf"), QDir::toNativeSeparators(zipPath),
                QStringLiteral("-C"), QDir::toNativeSeparators(extractDir)
                }, Stage::InstallingTools);
            return;
        }
    }

    const QString extractDir = QDir::tempPath() + QStringLiteral("/md_ffmpeg_extract");
    if (QDir(extractDir).exists()) {
        QDir dir(extractDir);
        const QStringList entries = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString& sub : entries) {
            const QString candidate = extractDir + QLatin1Char('/') + sub + QStringLiteral("/bin/ffmpeg.exe");
            if (QFileInfo::exists(candidate)) {
                const QString dst = binDir + QStringLiteral("/ffmpeg.exe");
                QFile::remove(dst);
                QFile::copy(candidate, dst);
                break;
            }
        }
        QDir(extractDir).removeRecursively();
        QFile::remove(QDir::tempPath() + QStringLiteral("/md_ffmpeg.zip"));
    }

    m_stage = Stage::Idle;
    if (toolsReady()) {
        emit toolsInstallFinished(true, QString());
    }
    else {
        emit toolsInstallFinished(false, QStringLiteral("Nu s-au putut instala automat yt-dlp și FFmpeg."));
    }
}

void Downloader::fetchInfo(const QString& url, const QString& cookiesPath)
{
    if (isBusy()) {
        return;
    }
    const QString ytDlp = findYtDlp();
    if (ytDlp.isEmpty()) {
        emit infoError(QStringLiteral("yt-dlp lipsește. Apasă „Instalează automat”."));
        return;
    }

    m_cancelled = false;
    m_opts.url = url.trimmed();

    QStringList args = commonYtDlpArgs(cookiesPath);
    // Mult mai rapid și cu mult mai puțin RAM decât --dump-single-json.
    args << QStringLiteral("--skip-download")
        << QStringLiteral("--no-playlist")
        << QStringLiteral("--print")
        << QStringLiteral("%(title)s%1%(uploader)s%1%(duration)s%1%(thumbnail)s").arg(QLatin1String(kInfoSep))
        << url.trimmed();

    runProcess(ytDlp, args, Stage::FetchingInfo);
}

void Downloader::startDownload(const DownloadOptions& opts)
{
    if (isBusy()) {
        return;
    }
    const QString ytDlp = findYtDlp();
    if (ytDlp.isEmpty()) {
        emit downloadFinished(false, QStringLiteral("yt-dlp lipsește. Apasă „Instalează automat”."), opts.outputDir);
        return;
    }

    m_cancelled = false;
    m_opts = opts;
    m_lastOutputPath.clear();
    m_cutSourcePath.clear();
    m_detectedTitle = opts.knownTitle;

    QDir().mkpath(opts.outputDir);

    // Tăiere locală în 2 pași: salvăm sursa temporară chiar în folderul destinație pentru a evita copierea între discuri.
    if (opts.useCut && !opts.isPlaylist) {
        cleanupTempFiles(opts.outputDir);
        QStringList args = commonYtDlpArgs(opts.cookiesPath);
        args << QStringLiteral("--no-playlist")
            << QStringLiteral("--newline")
            << QStringLiteral("--print") << QStringLiteral("before_dl:MD_TITLE:%(title)s")
            << QStringLiteral("--print") << QStringLiteral("after_move:MD_FILE:%(filepath)s");

        if (opts.format == QLatin1String("mp3")) {
            args << QStringLiteral("-x")
                << QStringLiteral("--audio-format") << QStringLiteral("mp3")
                << QStringLiteral("--audio-quality") << (opts.audioBitrate + QStringLiteral("K"))
                << QStringLiteral("--embed-metadata")
                << QStringLiteral("--embed-thumbnail")
                << QStringLiteral("--postprocessor-args")
                << QStringLiteral("ExtractAudio+ffmpeg_o:-ar 44100 -id3v2_version 3");
        }
        else {
            args << QStringLiteral("-f") << mp4FormatSelector(opts.videoQuality)
                << QStringLiteral("--merge-output-format") << QStringLiteral("mp4");
        }

        const QString tempOut = opts.outputDir + QStringLiteral("/.md_cut_source.%(ext)s");
        args << QStringLiteral("-o") << QDir::toNativeSeparators(tempOut)
            << opts.url.trimmed();

        emit progressChanged(0, QStringLiteral("Se descarcă sursa pentru tăiere..."), false);
        runProcess(ytDlp, args, Stage::DownloadingForCut);
        return;
    }

    QStringList args = commonYtDlpArgs(opts.cookiesPath);
    args << QStringLiteral("--newline")
        << QStringLiteral("--print") << QStringLiteral("after_move:MD_FILE:%(filepath)s");

    if (opts.isPlaylist) {
        args << QStringLiteral("--yes-playlist");
    }
    else {
        args << QStringLiteral("--no-playlist");
    }

    if (opts.downloadSubtitles) {
        args << QStringLiteral("--write-subs")
            << QStringLiteral("--write-auto-subs")
            << QStringLiteral("--sub-langs") << QStringLiteral("ro,en")
            << QStringLiteral("--sub-format") << QStringLiteral("srt/best");
    }

    if (opts.format == QLatin1String("mp3")) {
        args << QStringLiteral("-x")
            << QStringLiteral("--audio-format") << QStringLiteral("mp3")
            << QStringLiteral("--audio-quality") << (opts.audioBitrate + QStringLiteral("K"))
            << QStringLiteral("--embed-metadata")
            << QStringLiteral("--embed-thumbnail")
            << QStringLiteral("--postprocessor-args")
            << QStringLiteral("ExtractAudio+ffmpeg_o:-ar 44100 -id3v2_version 3");
    }
    else {
        args << QStringLiteral("-f") << mp4FormatSelector(opts.videoQuality)
            << QStringLiteral("--merge-output-format") << QStringLiteral("mp4");
    }

    const QString outTemplate = opts.outputDir + QStringLiteral("/%(title)s.%(ext)s");
    args << QStringLiteral("-o") << QDir::toNativeSeparators(outTemplate)
        << opts.url.trimmed();

    emit progressChanged(0, QStringLiteral("Se pornește descărcarea..."), false);
    runProcess(ytDlp, args, Stage::Downloading);
}

void Downloader::runProcess(const QString& program, const QStringList& args, Stage stage)
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->deleteLater();
        m_process = nullptr;
    }

    m_stage = stage;
    m_stdoutBuf.clear();
    m_stderrBuf.clear();

    m_process = new QProcess(this);
    m_process->setProcessEnvironment(utf8Environment());

    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        const QString chunk = QString::fromUtf8(m_process->readAllStandardOutput());
        if (m_stage == Stage::FetchingInfo) {
            m_stdoutBuf += chunk;
            return;
        }

        const QStringList lines = chunk.split(QRegularExpression(QStringLiteral("[\r\n]+")), Qt::SkipEmptyParts);
        static const QRegularExpression pctRe(QStringLiteral(R"(\[download\]\s+(\d+(?:\.\d+)?)%)"));

        for (const QString& line : lines) {
            if (line.startsWith(QStringLiteral("MD_FILE:"))) {
                const QString path = line.mid(8).trimmed();
                if (!path.isEmpty()) {
                    m_lastOutputPath = path;
                }
                continue;
            }
            if (line.startsWith(QStringLiteral("MD_TITLE:"))) {
                const QString title = line.mid(9).trimmed();
                if (!title.isEmpty()) {
                    m_detectedTitle = title;
                }
                continue;
            }
            if (m_stage == Stage::Downloading || m_stage == Stage::DownloadingForCut) {
                const auto m = pctRe.match(line);
                if (m.hasMatch()) {
                    const int pct = static_cast<int>(m.captured(1).toDouble());
                    emit progressChanged(pct, QStringLiteral("Descărcare... %1%").arg(pct), false);
                }
                else if (line.contains(QStringLiteral("[ExtractAudio]")) ||
                    line.contains(QStringLiteral("[Merger]")) ||
                    line.contains(QStringLiteral("[EmbedThumbnail]"))) {
                    emit progressChanged(100, QStringLiteral("Se procesează fișierul..."), true);
                }
            }
        }
        });

    connect(m_process, &QProcess::readyReadStandardError, this, [this]() {
        m_stderrBuf += QString::fromUtf8(m_process->readAllStandardError());
        });

    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        if (m_cancelled) {
            return;
        }
        const Stage prev = m_stage;
        if (prev == Stage::DetectingEncoder) {
            startNextEncoderTest();
            return;
        }
        m_stage = Stage::Idle;
        const QString msg = m_process ? m_process->errorString() : QStringLiteral("Eroare la pornirea procesului.");
        if (prev == Stage::InstallingTools) {
            emit toolsInstallFinished(false, msg);
        }
        else if (prev == Stage::FetchingInfo) {
            emit infoError(msg);
        }
        else {
            emit downloadFinished(false, msg, m_opts.outputDir);
        }
        });

    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
            if (m_cancelled) {
                return;
            }

            const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0);
            const Stage finishedStage = m_stage;

            if (finishedStage == Stage::InstallingTools) {
                if (!ok) {
                    m_stage = Stage::Idle;
                    emit toolsInstallFinished(false, friendlyError(m_stderrBuf));
                    return;
                }
                startNextInstallStep();
                return;
            }

            if (finishedStage == Stage::FetchingInfo) {
                m_stage = Stage::Idle;
                if (!ok) {
                    emit infoError(friendlyError(m_stderrBuf));
                    return;
                }
                const QStringList lines = m_stdoutBuf.split(QRegularExpression(QStringLiteral("[\r\n]+")), Qt::SkipEmptyParts);
                QString infoLine;
                for (const QString& l : lines) {
                    if (l.contains(QLatin1String(kInfoSep))) {
                        infoLine = l;
                        break;
                    }
                }
                const QStringList parts = infoLine.split(QLatin1String(kInfoSep));
                if (parts.size() < 4) {
                    emit infoError(QStringLiteral("Nu am putut citi informațiile despre video."));
                    return;
                }
                VideoInfo info;
                info.url = m_opts.url;
                info.title = cleanYtDlpField(parts.at(0));
                info.uploader = cleanYtDlpField(parts.at(1));
                info.durationSeconds = static_cast<int>(cleanYtDlpField(parts.at(2)).toDouble());
                info.durationText = formatDuration(info.durationSeconds);
                info.thumbnailUrl = cleanYtDlpField(parts.at(3));
                emit infoReady(info);
                return;
            }

            if (finishedStage == Stage::Downloading) {
                if (!ok) {
                    m_stage = Stage::Idle;
                    emit downloadFinished(false, friendlyError(m_stderrBuf), m_opts.outputDir);
                    return;
                }
                proceedAfterDownload();
                return;
            }

            if (finishedStage == Stage::DownloadingForCut) {
                if (!ok) {
                    m_stage = Stage::Idle;
                    cleanupTempFiles(m_opts.outputDir);
                    emit downloadFinished(false, friendlyError(m_stderrBuf), m_opts.outputDir);
                    return;
                }
                m_cutSourcePath = m_lastOutputPath;
                if (m_cutSourcePath.isEmpty() || !QFileInfo::exists(m_cutSourcePath)) {
                    QDir outDir(m_opts.outputDir);
                    const QStringList found = outDir.entryList(QStringList{ QStringLiteral(".md_cut_source.*") }, QDir::Files | QDir::Hidden);
                    if (!found.isEmpty()) {
                        m_cutSourcePath = outDir.absoluteFilePath(found.first());
                    }
                }
                if (m_opts.format == QLatin1String("mp3") || findFfmpeg().isEmpty()) {
                    startLocalCut(m_cutSourcePath, false);
                }
                else {
                    startCodecProbe(m_cutSourcePath, Stage::ProbingCutSource);
                }
                return;
            }

            if (finishedStage == Stage::ProbingCodec) {
                if (isCodecUniversal(m_stderrBuf)) {
                    m_stage = Stage::Idle;
                    emit progressChanged(100, QStringLiteral("Gata!"), false);
                    emit downloadFinished(true, QStringLiteral("Descărcare finalizată (MP4 universal, fără recodare)."), m_opts.outputDir);
                }
                else {
                    ensureEncoderThenRun(false);
                }
                return;
            }

            if (finishedStage == Stage::ProbingCutSource) {
                if (isCodecUniversal(m_stderrBuf)) {
                    startLocalCut(m_cutSourcePath, true);
                }
                else {
                    ensureEncoderThenRun(true);
                }
                return;
            }

            if (finishedStage == Stage::DetectingEncoder) {
                if (ok && m_encoderTestIndex > 0 && m_encoderTestIndex <= m_encoderCandidates.size()) {
                    saveCachedEncoder(m_encoderCandidates.at(m_encoderTestIndex - 1));
                    if (m_pendingEncoderForCut) {
                        startLocalCut(m_cutSourcePath, false);
                    }
                    else {
                        startUniversalTranscode(m_lastOutputPath);
                    }
                    return;
                }
                startNextEncoderTest();
                return;
            }

            if (finishedStage == Stage::Transcoding) {
                m_stage = Stage::Idle;
                if (!ok) {
                    emit downloadFinished(false, friendlyError(m_stderrBuf), m_opts.outputDir);
                    return;
                }
                const QString tmpFixed = m_lastOutputPath + QStringLiteral(".universal.mp4");
                if (QFileInfo::exists(tmpFixed)) {
                    QFile::remove(m_lastOutputPath);
                    QFile::rename(tmpFixed, m_lastOutputPath);
                }
                emit progressChanged(100, QStringLiteral("Gata!"), false);
                emit downloadFinished(true, QStringLiteral("Descărcare finalizată și convertită în MP4 universal."), m_opts.outputDir);
                return;
            }

            if (finishedStage == Stage::CuttingLocal) {
                cleanupTempFiles(m_opts.outputDir);
                m_cutSourcePath.clear();
                m_stage = Stage::Idle;
                if (!ok) {
                    emit downloadFinished(false, friendlyError(m_stderrBuf), m_opts.outputDir);
                    return;
                }
                emit progressChanged(100, QStringLiteral("Gata!"), false);
                emit downloadFinished(true, QStringLiteral("Secvență tăiată și salvată cu succes."), m_opts.outputDir);
                return;
            }
        });

    m_process->start(program, args);
}

bool Downloader::isCodecUniversal(const QString& stderrText) const
{
    const QString info = stderrText.toLower();
    const bool hasH264 = info.contains(QStringLiteral("video: h264"));
    const bool hasYuv420p = info.contains(QStringLiteral("yuv420p"));
    const bool hasAac = info.contains(QStringLiteral("audio: aac")) || !info.contains(QStringLiteral("audio:"));
    return hasH264 && hasYuv420p && hasAac;
}

void Downloader::proceedAfterDownload()
{
    if (m_opts.format == QLatin1String("mp4") && !m_opts.isPlaylist &&
        !m_lastOutputPath.isEmpty() && QFileInfo::exists(m_lastOutputPath) && !findFfmpeg().isEmpty()) {
        startCodecProbe(m_lastOutputPath, Stage::ProbingCodec);
        return;
    }

    m_stage = Stage::Idle;
    emit progressChanged(100, QStringLiteral("Gata!"), false);
    emit downloadFinished(true, QStringLiteral("Descărcare finalizată cu succes."), m_opts.outputDir);
}

void Downloader::startCodecProbe(const QString& filePath, Stage stage)
{
    emit progressChanged(100, QStringLiteral("Se verifică compatibilitatea MP4..."), true);
    runProcess(findFfmpeg(), {
        QStringLiteral("-hide_banner"),
        QStringLiteral("-i"),
        QDir::toNativeSeparators(filePath)
        }, stage);
}

void Downloader::ensureEncoderThenRun(bool forCut)
{
    const QString cached = loadCachedEncoder();
    if (!cached.isEmpty()) {
        m_cachedEncoder = cached;
        if (forCut) {
            startLocalCut(m_cutSourcePath, false);
        }
        else {
            startUniversalTranscode(m_lastOutputPath);
        }
        return;
    }

    m_pendingEncoderForCut = forCut;
    m_encoderCandidates = {
        QStringLiteral("h264_nvenc"),
        QStringLiteral("h264_qsv"),
        QStringLiteral("h264_amf")
    };
    m_encoderTestIndex = 0;
    emit progressChanged(100, QStringLiteral("Se detectează accelerarea video..."), true);
    startNextEncoderTest();
}

void Downloader::startNextEncoderTest()
{
    if (m_encoderTestIndex >= m_encoderCandidates.size()) {
        saveCachedEncoder(QStringLiteral("libx264"));
        if (m_pendingEncoderForCut) {
            startLocalCut(m_cutSourcePath, false);
        }
        else {
            startUniversalTranscode(m_lastOutputPath);
        }
        return;
    }

    const QString enc = m_encoderCandidates.at(m_encoderTestIndex++);
    runProcess(findFfmpeg(), {
        QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-f"), QStringLiteral("lavfi"),
        QStringLiteral("-i"), QStringLiteral("nullsrc=s=256x256:d=0.1"),
        QStringLiteral("-c:v"), enc,
        QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
        QStringLiteral("-f"), QStringLiteral("null"), QStringLiteral("-")
        }, Stage::DetectingEncoder);
}

void Downloader::startUniversalTranscode(const QString& filePath)
{
    const QString ffmpeg = findFfmpeg();
    const QString encoder = m_cachedEncoder.isEmpty() ? QStringLiteral("libx264") : m_cachedEncoder;
    const QString tmpOut = filePath + QStringLiteral(".universal.mp4");

    emit progressChanged(100, QStringLiteral("Se convertește în MP4 universal (%1)...").arg(encoder), true);

    QStringList args = {
        QStringLiteral("-y"),
        QStringLiteral("-hide_banner"),
        QStringLiteral("-i"), QDir::toNativeSeparators(filePath),
        QStringLiteral("-c:v"), encoder
    };
    if (encoder == QLatin1String("libx264")) {
        args << QStringLiteral("-preset") << QStringLiteral("superfast")
            << QStringLiteral("-crf") << QStringLiteral("23");
    }
    args << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p")
        << QStringLiteral("-c:a") << QStringLiteral("aac")
        << QStringLiteral("-b:a") << QStringLiteral("192k")
        << QStringLiteral("-movflags") << QStringLiteral("+faststart")
        << QDir::toNativeSeparators(tmpOut);

    runProcess(ffmpeg, args, Stage::Transcoding);
}

void Downloader::startLocalCut(const QString& sourcePath, bool copyStream)
{
    const QString ffmpeg = findFfmpeg();
    if (ffmpeg.isEmpty() || sourcePath.isEmpty() || !QFileInfo::exists(sourcePath)) {
        cleanupTempFiles(m_opts.outputDir);
        m_stage = Stage::Idle;
        emit downloadFinished(false, QStringLiteral("Fișierul sursă pentru tăiere nu a fost găsit."), m_opts.outputDir);
        return;
    }

    const QString baseTitle = sanitizeFileName(m_detectedTitle.isEmpty() ? m_opts.knownTitle : m_detectedTitle);
    const QString ext = (m_opts.format == QLatin1String("mp3")) ? QStringLiteral("mp3") : QStringLiteral("mp4");
    const QString tag = QStringLiteral("[%1_%2]").arg(formatTimeTag(m_opts.startTime), formatTimeTag(m_opts.endTime));
    const QString outputPath = m_opts.outputDir + QLatin1Char('/') + baseTitle + QLatin1Char(' ') + tag + QLatin1Char('.') + ext;

    emit progressChanged(100, copyStream
        ? QStringLiteral("Tăiere rapidă (fără recodare)...")
        : QStringLiteral("Se taie secvența local..."), true);

    QStringList args = {
        QStringLiteral("-y"),
        QStringLiteral("-hide_banner")
    };
    if (!m_opts.startTime.trimmed().isEmpty()) {
        args << QStringLiteral("-ss") << m_opts.startTime.trimmed();
    }
    if (!m_opts.endTime.trimmed().isEmpty()) {
        args << QStringLiteral("-to") << m_opts.endTime.trimmed();
    }
    args << QStringLiteral("-i") << QDir::toNativeSeparators(sourcePath);

    if (m_opts.format == QLatin1String("mp3")) {
        args << QStringLiteral("-map") << QStringLiteral("0:a:0")
            << QStringLiteral("-map") << QStringLiteral("0:v?")
            << QStringLiteral("-c:a") << QStringLiteral("libmp3lame")
            << QStringLiteral("-b:a") << (m_opts.audioBitrate + QStringLiteral("k"))
            << QStringLiteral("-ar") << QStringLiteral("44100")
            << QStringLiteral("-c:v") << QStringLiteral("copy")
            << QStringLiteral("-id3v2_version") << QStringLiteral("3");
    }
    else if (copyStream) {
        args << QStringLiteral("-c") << QStringLiteral("copy")
            << QStringLiteral("-movflags") << QStringLiteral("+faststart");
    }
    else {
        const QString encoder = m_cachedEncoder.isEmpty() ? QStringLiteral("libx264") : m_cachedEncoder;
        args << QStringLiteral("-c:v") << encoder;
        if (encoder == QLatin1String("libx264")) {
            args << QStringLiteral("-preset") << QStringLiteral("superfast")
                << QStringLiteral("-crf") << QStringLiteral("23");
        }
        args << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p")
            << QStringLiteral("-c:a") << QStringLiteral("aac")
            << QStringLiteral("-b:a") << QStringLiteral("192k")
            << QStringLiteral("-movflags") << QStringLiteral("+faststart");
    }

    args << QDir::toNativeSeparators(outputPath);
    runProcess(ffmpeg, args, Stage::CuttingLocal);
}