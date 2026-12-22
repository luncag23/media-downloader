#include "Downloader.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <cmath>

Downloader::Downloader(QObject* parent)
    : QObject(parent),
    m_process(new QProcess(this)) {
    refreshTools();

    connect(m_process, &QProcess::readyReadStandardOutput,
        this, &Downloader::onReadyReadStdOut);
    connect(m_process, &QProcess::readyReadStandardError,
        this, &Downloader::onReadyReadStdErr);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, &Downloader::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred,
        this, &Downloader::onProcessError);
}

Downloader::~Downloader() {
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

void Downloader::refreshTools() {
    m_ytDlpPath = findExecutable("yt-dlp");
    m_ffmpegPath = findExecutable("ffmpeg");
}

bool Downloader::isBusy() const {
    return m_mode != Mode::Idle && m_process->state() != QProcess::NotRunning;
}

QString Downloader::findExecutable(const QString& baseName) {
#ifdef Q_OS_WIN
    const QString exeName = baseName.endsWith(".exe", Qt::CaseInsensitive)
        ? baseName
        : baseName + ".exe";
#else
    const QString exeName = baseName;
#endif

    const QString appDir = QCoreApplication::applicationDirPath();
    const QString appDataBin = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + "/bin/" + exeName;

    const QStringList candidates = {
        QDir(appDir).filePath("bin/" + exeName),
        QDir(appDir).filePath(exeName),
        appDataBin
    };

    for (const QString& candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.exists() && info.isFile()) {
            return QDir::toNativeSeparators(info.absoluteFilePath());
        }
    }

    return QStandardPaths::findExecutable(exeName);
}

QString Downloader::buildVideoFormatSelector(const QString& quality) {
    if (quality == "1080" || quality == "720" || quality == "480") {
        return QString(
            "bv*[height<=%1][vcodec^=avc1]+ba[acodec^=mp4a]/"
            "b[height<=%1][ext=mp4]/"
            "bv*[height<=%1]+ba/b[height<=%1]"
        ).arg(quality);
    }

    return "bv*[vcodec^=avc1]+ba[acodec^=mp4a]/b[ext=mp4]/bv*+ba/b";
}

QString Downloader::sanitizeFilename(const QString& name) {
    static const QRegularExpression invalidChars(R"([\\/:*?"<>|]+)");
    QString clean = name;
    clean.replace(invalidChars, " ");
    clean = clean.simplified();
    if (clean.length() > 95) {
        clean = clean.left(95).trimmed();
    }
    return clean.isEmpty() ? "clip" : clean;
}

QString Downloader::stripAnsi(const QString& text) {
    static const QRegularExpression ansiRegex(R"(\x1B\[[0-9;]*[A-Za-z])");
    QString clean = text;
    clean.remove(ansiRegex);
    return clean;
}

QString Downloader::friendlyError(const QString& rawError) {
    const QString lower = rawError.toLower();

    if (lower.contains("unsupported url") || lower.contains("is not a valid url")) {
        return "Linkul introdus nu este valid sau platforma nu este suportată.";
    }
    if (lower.contains("private video")) {
        return "Videoclipul este privat. Poți adăuga un fișier cookies.txt în setări.";
    }
    if (lower.contains("video unavailable") || lower.contains("not available") || lower.contains("has been removed")) {
        return "Videoclipul nu mai este disponibil sau a fost șters.";
    }
    if (lower.contains("sign in to confirm") || lower.contains("cookies")) {
        return "Platforma cere autentificare sau verificare anti-bot. Încearcă cu un fișier cookies.txt.";
    }
    if ((lower.contains("ffmpeg") || lower.contains("ffprobe")) &&
        (lower.contains("not found") || lower.contains("not installed"))) {
        return "FFmpeg lipsește. Repornește aplicația pentru instalare automată.";
    }
    if (lower.contains("unable to download") || lower.contains("getaddrinfo failed") ||
        lower.contains("timed out") || lower.contains("network")) {
        return "Eroare de conexiune la internet. Verifică rețeaua și încearcă din nou.";
    }
    if (lower.contains("no space left") || lower.contains("disk full")) {
        return "Nu există suficient spațiu liber pe disc.";
    }

    const QString trimmed = stripAnsi(rawError).trimmed();
    if (trimmed.isEmpty()) {
        return "A apărut o eroare neașteptată în timpul execuției.";
    }

    const QStringList lines = trimmed.split('\n', Qt::SkipEmptyParts);
    return lines.isEmpty() ? trimmed : lines.last().trimmed();
}

void Downloader::fetchInfo(const QString& url, const QString& cookiesPath) {
    if (isBusy()) {
        emit errorOccurred("Există deja o operațiune în curs.");
        return;
    }

    refreshTools();
    if (!hasYtDlp()) {
        emit errorOccurred("Nu s-a găsit yt-dlp.exe. Repornește aplicația pentru instalare automată.");
        return;
    }

    const QString cleanUrl = url.trimmed();
    if (cleanUrl.isEmpty()) {
        emit errorOccurred("Te rog introdu un link valid.");
        return;
    }

    resetState();
    m_mode = Mode::FetchInfo;
    emit statusChanged("Se verifică informațiile videoclipului...");

    QStringList args = {
        "--force-ipv4",
        "--dump-json",
        "--no-playlist",
        "--no-warnings"
    };

    if (!cookiesPath.isEmpty() && QFileInfo::exists(cookiesPath)) {
        args << "--cookies" << cookiesPath;
    }

    args << cleanUrl;
    m_process->start(m_ytDlpPath, args);
}

void Downloader::startDownload(const DownloadOptions& options) {
    if (isBusy()) {
        emit errorOccurred("Există deja o descărcare în curs.");
        return;
    }

    refreshTools();
    if (!hasYtDlp()) {
        emit errorOccurred("Nu s-a găsit yt-dlp.exe. Repornește aplicația pentru instalare automată.");
        return;
    }
    if (!hasFfmpeg()) {
        emit errorOccurred("Nu s-a găsit ffmpeg.exe. Repornește aplicația pentru instalare automată.");
        return;
    }

    const QString cleanUrl = options.url.trimmed();
    if (cleanUrl.isEmpty()) {
        emit errorOccurred("Te rog introdu un link valid.");
        return;
    }

    QDir dir(options.outputDir);
    if (!dir.exists() && !dir.mkpath(".")) {
        emit errorOccurred("Folderul de destinație nu există și nu a putut fi creat.");
        return;
    }

    resetState();
    m_mode = Mode::Download;
    m_activeOptions = options;
    m_tempMediaPath.clear();
    m_sourceTitle.clear();
    m_finalMediaPath.clear();

    emit processingChanged(false);
    emit progressChanged(0, "", "");
    emit statusChanged("Se pregătește descărcarea...");

    const QString ffmpegDir = QFileInfo(m_ffmpegPath).absolutePath();
    const bool willCutLocally = options.useSection && !options.downloadPlaylist;

    QString outputTemplate;
    if (willCutLocally) {
        // Descarcă întâi în %TEMP%, apoi ffmpeg taie 100% local (zero erori TCP -138)
        outputTemplate = QDir::temp().filePath("md_cut_source.%(ext)s");
    }
    else if (options.downloadPlaylist) {
        outputTemplate = QDir(options.outputDir).filePath("%(playlist_title,title)s/%(title).120s.%(ext)s");
    }
    else {
        outputTemplate = QDir(options.outputDir).filePath("%(title).120s.%(ext)s");
    }

    QStringList args = {
        "--force-ipv4",
        options.downloadPlaylist ? "--yes-playlist" : "--no-playlist",
        "--newline",
        "--no-warnings",
        "--windows-filenames",
        "--ffmpeg-location", ffmpegDir,
        "--progress-template",
        "download:PROG|%(progress._percent_str)s|%(progress._speed_str)s|%(progress._eta_str)s",
        "--print", "after_move:FILE|%(filepath)s",
        "--print", "after_move:TITLE|%(title)s",
        "-o", outputTemplate
    };

    if (!options.cookiesPath.isEmpty() && QFileInfo::exists(options.cookiesPath)) {
        args << "--cookies" << options.cookiesPath;
    }

    if (options.format.toLower() == "mp3") {
        QString bitrate = options.audioBitrate;
        if (bitrate != "128" && bitrate != "192" && bitrate != "320") {
            bitrate = "192";
        }
        args << "-x"
            << "--audio-format" << "mp3"
            << "--audio-quality" << (bitrate + "K")
            << "--embed-metadata";

        if (!willCutLocally) {
            args << "--embed-thumbnail";
        }
        args << "--postprocessor-args" << "ExtractAudio+ffmpeg_o:-c:a libmp3lame -ar 44100";
    }
    else {
        args << "-f" << buildVideoFormatSelector(options.videoQuality)
            << "--merge-output-format" << "mp4";

        if (!willCutLocally) {
            args << "--recode-video" << "mp4"
                << "--postprocessor-args"
                << "VideoConvertor+ffmpeg_o:-c:v libx264 -pix_fmt yuv420p -preset fast -crf 22 -c:a aac -b:a 192k -movflags +faststart";
        }

        if (options.embedSubtitles) {
            args << "--write-subs"
                << "--write-auto-subs"
                << "--sub-langs" << "ro,en"
                << "--embed-subs";
        }
    }

    args << cleanUrl;
    m_process->start(m_ytDlpPath, args);
}

void Downloader::startLocalCut() {
    QString safeStart = m_activeOptions.sectionStart.trimmed();
    QString safeEnd = m_activeOptions.sectionEnd.trimmed();
    safeStart.replace(':', '-');
    safeEnd.replace(':', '-');

    const QString ext = (m_activeOptions.format.toLower() == "mp3") ? "mp3" : "mp4";
    const QString baseTitle = sanitizeFilename(m_sourceTitle);
    const QString outFile = QDir(m_activeOptions.outputDir).filePath(
        QString("%1 [%2_%3].%4").arg(baseTitle, safeStart, safeEnd, ext)
    );
    m_finalMediaPath = QDir::toNativeSeparators(outFile);

    resetState();
    m_mode = Mode::CutLocal;
    emit processingChanged(true);
    emit statusChanged("Se taie secvența local cu FFmpeg...");

    QStringList ffArgs = {
        "-y",
        "-ss", m_activeOptions.sectionStart.trimmed(),
        "-to", m_activeOptions.sectionEnd.trimmed(),
        "-i", m_tempMediaPath,
        "-map_metadata", "0"
    };

    if (ext == "mp3") {
        QString bitrate = m_activeOptions.audioBitrate;
        if (bitrate != "128" && bitrate != "192" && bitrate != "320") {
            bitrate = "192";
        }
        ffArgs << "-vn"
            << "-c:a" << "libmp3lame"
            << "-b:a" << (bitrate + "k")
            << "-ar" << "44100"
            << outFile;
    }
    else {
        ffArgs << "-c:v" << "libx264"
            << "-pix_fmt" << "yuv420p"
            << "-preset" << "fast"
            << "-crf" << "22"
            << "-c:a" << "aac"
            << "-b:a" << "192k"
            << "-movflags" << "+faststart"
            << outFile;
    }

    m_process->start(m_ffmpegPath, ffArgs);
}

void Downloader::updateEngine() {
    if (isBusy()) {
        emit errorOccurred("Așteaptă finalizarea operațiunii curente înainte de actualizare.");
        return;
    }

    refreshTools();
    if (!hasYtDlp()) {
        emit errorOccurred("Nu s-a găsit yt-dlp.exe. Repornește aplicația pentru instalare automată.");
        return;
    }

    resetState();
    m_mode = Mode::Update;
    emit processingChanged(true);
    emit statusChanged("Se actualizează motorul yt-dlp...");

    m_process->start(m_ytDlpPath, { "-U" });
}

void Downloader::installMissingTools() {
    if (isBusy()) {
        return;
    }

    refreshTools();
    if (hasYtDlp() && hasFfmpeg()) {
        emit toolsInstallFinished(true, "Toate componentele sunt deja instalate.");
        return;
    }

    const QString binDir = QDir::toNativeSeparators(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/bin"
    );
    QDir().mkpath(binDir);

    resetState();
    m_mode = Mode::InstallTools;
    emit processingChanged(true);
    emit statusChanged("Se descarcă automat componentele necesare (yt-dlp / FFmpeg)...");

#ifdef Q_OS_WIN
    const QString psScript = QString(
        "$ErrorActionPreference = 'Stop'\n"
        "$binDir = '%1'\n"
        "New-Item -ItemType Directory -Force -Path $binDir | Out-Null\n"
        "%2"
        "%3"
    ).arg(
        QString(binDir).replace("'", "''"),
        hasYtDlp() ? "" :
        "Write-Output 'STATUS|Se descarcă yt-dlp.exe...'\n"
        "& curl.exe -L --fail --retry 3 -sS -o (Join-Path $binDir 'yt-dlp.exe') "
        "'https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe'\n"
        "if ($LASTEXITCODE -ne 0) { throw \"curl yt-dlp failed (exit $LASTEXITCODE)\" }\n",
        hasFfmpeg() ? "" :
        "Write-Output 'STATUS|Se descarcă FFmpeg (poate dura 1 minut)...'\n"
        "$zip = Join-Path $env:TEMP 'ffmpeg-essentials.zip'\n"
        "$tmp = Join-Path $env:TEMP 'ffmpeg-extract'\n"
        "if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }\n"
        "New-Item -ItemType Directory -Force -Path $tmp | Out-Null\n"
        "& curl.exe -L --fail --retry 3 -sS -o $zip "
        "'https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip'\n"
        "if ($LASTEXITCODE -ne 0) { throw \"curl ffmpeg failed (exit $LASTEXITCODE)\" }\n"
        "Write-Output 'STATUS|Se extrage ffmpeg.exe...'\n"
        "& tar.exe -xf $zip -C $tmp\n"
        "if ($LASTEXITCODE -ne 0) { throw \"tar extract failed (exit $LASTEXITCODE)\" }\n"
        "$exe = Get-ChildItem -Path $tmp -Recurse -Filter 'ffmpeg.exe' | Select-Object -First 1\n"
        "if (-not $exe) { throw 'Nu s-a găsit ffmpeg.exe în arhivă.' }\n"
        "Copy-Item $exe.FullName (Join-Path $binDir 'ffmpeg.exe') -Force\n"
        "Remove-Item $zip -Force -ErrorAction SilentlyContinue\n"
        "Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue\n"
    );

    m_process->start("powershell.exe", {
        "-NoProfile",
        "-NonInteractive",
        "-ExecutionPolicy", "Bypass",
        "-Command", psScript
        });
#else
    m_mode = Mode::Idle;
    emit processingChanged(false);
    emit toolsInstallFinished(false, "Instalarea automată este configurată momentan doar pentru Windows.");
#endif
}

void Downloader::cancel() {
    if (m_mode == Mode::Idle || m_process->state() == QProcess::NotRunning) {
        return;
    }

    m_cancelled = true;
    emit statusChanged("Se anulează operațiunea...");

    m_process->terminate();

    QTimer::singleShot(1500, this, [this]() {
        if (m_process && m_process->state() != QProcess::NotRunning && m_cancelled) {
            m_process->kill();
        }
        });
}

void Downloader::onReadyReadStdOut() {
    const QString chunk = QString::fromUtf8(m_process->readAllStandardOutput());

    if (m_mode == Mode::FetchInfo) {
        m_stdoutBuffer += chunk;
        return;
    }

    QString normalized = chunk;
    normalized.replace("\r\n", "\n");
    normalized.replace('\r', '\n');

    m_stdoutLineBuffer += normalized;
    const QStringList lines = m_stdoutLineBuffer.split('\n');
    m_stdoutLineBuffer = lines.last();

    for (int i = 0; i < lines.size() - 1; ++i) {
        processOutputLine(lines[i]);
    }
}

void Downloader::onReadyReadStdErr() {
    m_stderrBuffer += QString::fromUtf8(m_process->readAllStandardError());
}

void Downloader::processOutputLine(const QString& rawLine) {
    const QString line = stripAnsi(rawLine).trimmed();
    if (line.isEmpty()) {
        return;
    }

    if (m_mode == Mode::Download) {
        if (line.startsWith("FILE|")) {
            m_tempMediaPath = line.mid(5).trimmed();
            return;
        }
        if (line.startsWith("TITLE|")) {
            m_sourceTitle = line.mid(6).trimmed();
            return;
        }
        if (line.startsWith("PROG|")) {
            if (m_isProcessing) {
                m_isProcessing = false;
                emit processingChanged(false);
            }
            const QStringList parts = line.split('|');
            if (parts.size() >= 4) {
                QString percentStr = parts[1];
                percentStr.remove('%');
                percentStr = percentStr.trimmed();

                bool ok = false;
                const double percentVal = percentStr.toDouble(&ok);
                const int percent = ok ? qBound(0, static_cast<int>(std::round(percentVal)), 100) : 0;
                emit progressChanged(percent, parts[2].trimmed(), parts[3].trimmed());
                emit statusChanged(QString("Se descarcă... %1%").arg(percent));
            }
            return;
        }

        if (line.contains("[ExtractAudio]") || line.contains("[Merger]") ||
            line.contains("[VideoConvertor]") || line.contains("[EmbedThumbnail]") ||
            line.contains("[EmbedSubtitle]") || line.contains("[Fixup")) {
            if (!m_isProcessing) {
                m_isProcessing = true;
                emit processingChanged(true);
            }
            emit statusChanged("Se procesează fișierul (compatibilitate universală / metadate)...");
            return;
        }
    }
    else if (m_mode == Mode::Update) {
        m_stdoutBuffer += line + '\n';
        emit statusChanged(line);
    }
    else if (m_mode == Mode::InstallTools) {
        if (line.startsWith("STATUS|")) {
            emit statusChanged(line.mid(7).trimmed());
        }
    }
}

void Downloader::handleFetchInfoFinished(int exitCode) {
    if (exitCode != 0) {
        emit errorOccurred(friendlyError(m_stderrBuffer));
        return;
    }

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(m_stdoutBuffer.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        emit errorOccurred("Nu s-au putut citi metadatele videoclipului.");
        return;
    }

    const QJsonObject obj = doc.object();
    MediaInfo info;
    info.title = obj.value("title").toString();
    info.uploader = obj.value("uploader").toString();
    info.platform = obj.value("extractor_key").toString();
    info.thumbnailUrl = obj.value("thumbnail").toString();
    info.durationSec = static_cast<int>(std::round(obj.value("duration").toDouble(0.0)));

    emit statusChanged("Informații încărcate.");
    emit infoReady(info);
}

void Downloader::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus) {
    if (!m_stdoutLineBuffer.trimmed().isEmpty()) {
        processOutputLine(m_stdoutLineBuffer);
        m_stdoutLineBuffer.clear();
    }

    const Mode finishedMode = m_mode;
    const bool wasCancelled = m_cancelled;
    m_mode = Mode::Idle;
    m_cancelled = false;
    m_isProcessing = false;
    emit processingChanged(false);

    if (wasCancelled) {
        if (!m_tempMediaPath.isEmpty() && m_activeOptions.useSection) {
            QFile::remove(m_tempMediaPath);
        }
        emit progressChanged(0, "", "");
        emit statusChanged("Operațiunea a fost anulată.");
        if (finishedMode == Mode::Download || finishedMode == Mode::CutLocal) {
            emit downloadFinished(false, "Descărcarea a fost anulată.");
        }
        else if (finishedMode == Mode::InstallTools) {
            emit toolsInstallFinished(false, "Instalarea componentelor a fost anulată.");
        }
        return;
    }

    if (finishedMode == Mode::FetchInfo) {
        handleFetchInfoFinished(exitCode);
        return;
    }

    if (finishedMode == Mode::Download) {
        const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0);
        if (ok && m_activeOptions.useSection && !m_activeOptions.downloadPlaylist) {
            if (!m_tempMediaPath.isEmpty() && QFileInfo::exists(m_tempMediaPath)) {
                startLocalCut();
                return;
            }
            emit statusChanged("Eroare la localizarea fișierului temporar.");
            emit downloadFinished(false, "Fișierul temporar pentru tăiere nu a fost găsit.");
            return;
        }

        if (ok) {
            emit progressChanged(100, "", "");
            emit statusChanged("Descărcare finalizată cu succes!");
            emit downloadFinished(true, "Fișierul a fost salvat și este gata de deschis pe orice dispozitiv.");
        }
        else {
            emit statusChanged("Eroare la descărcare.");
            emit downloadFinished(false, friendlyError(m_stderrBuffer));
        }
        return;
    }

    if (finishedMode == Mode::CutLocal) {
        const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0);
        if (!m_tempMediaPath.isEmpty()) {
            QFile::remove(m_tempMediaPath);
        }
        if (ok) {
            emit progressChanged(100, "", "");
            emit statusChanged("Secvență salvată cu succes!");
            emit downloadFinished(true, "Secvența a fost tăiată și salvată:\n" + m_finalMediaPath);
        }
        else {
            emit statusChanged("Eroare la tăierea secvenței.");
            emit downloadFinished(false, friendlyError(m_stderrBuffer));
        }
        return;
    }

    if (finishedMode == Mode::Update) {
        const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0);
        const QString summary = stripAnsi(m_stdoutBuffer + '\n' + m_stderrBuffer).trimmed();
        if (ok) {
            emit statusChanged("Motorul yt-dlp este la zi.");
            emit updateFinished(true, summary.isEmpty() ? "Actualizarea s-a încheiat." : summary);
        }
        else {
            emit statusChanged("Eroare la actualizare.");
            emit updateFinished(false, friendlyError(m_stderrBuffer));
        }
        return;
    }

    if (finishedMode == Mode::InstallTools) {
        refreshTools();
        const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0 && hasYtDlp() && hasFfmpeg());
        if (ok) {
            emit statusChanged("Componentele au fost instalate automat. Ești gata!");
            emit toolsInstallFinished(true, "yt-dlp și FFmpeg au fost instalate automat.");
        }
        else {
            const QString raw = stripAnsi(m_stderrBuffer).trimmed();
            emit statusChanged("Nu s-au putut descărca componentele.");
            emit toolsInstallFinished(false, raw.isEmpty() ? "Eroare necunoscută la descărcare." : raw);
        }
    }
}

void Downloader::onProcessError(QProcess::ProcessError /*error*/) {
    if (m_cancelled) {
        return;
    }

    const Mode failedMode = m_mode;
    m_mode = Mode::Idle;
    m_isProcessing = false;
    emit processingChanged(false);

    const QString msg = "Nu s-a putut porni procesul extern: " + m_process->errorString();
    emit statusChanged("Eroare la pornire.");

    if (failedMode == Mode::Download || failedMode == Mode::CutLocal) {
        emit downloadFinished(false, msg);
    }
    else if (failedMode == Mode::Update) {
        emit updateFinished(false, msg);
    }
    else if (failedMode == Mode::InstallTools) {
        emit toolsInstallFinished(false, msg);
    }
    else {
        emit errorOccurred(msg);
    }
}

void Downloader::resetState() {
    m_cancelled = false;
    m_isProcessing = false;
    m_stdoutBuffer.clear();
    m_stdoutLineBuffer.clear();
    m_stderrBuffer.clear();
}