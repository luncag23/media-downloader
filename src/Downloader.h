#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

struct VideoInfo {
    QString url;
    QString title;
    QString uploader;
    QString durationText;
    int durationSeconds = 0;
    QString thumbnailUrl;
};

struct DownloadOptions {
    QString url;
    QString outputDir;
    QString format;        // "mp4" sau "mp3"
    QString videoQuality;  // "best", "1080", "720", "480"
    QString audioBitrate;  // "320", "192", "128"
    QString cookiesPath;
    bool isPlaylist = false;
    bool downloadSubtitles = false;
    bool useCut = false;
    QString startTime;     // ex: "00:00:10"
    QString endTime;       // ex: "00:01:30"
    QString knownTitle;
};

class Downloader : public QObject {
    Q_OBJECT

public:
    explicit Downloader(QObject* parent = nullptr);
    ~Downloader() override;

    static QString appDataBinDir();
    static QString findYtDlp();
    static QString findFfmpeg();
    static bool toolsReady();
    static void cleanupTempFiles(const QString& extraDir = QString());

    void installTools();
    void fetchInfo(const QString& url, const QString& cookiesPath = QString());
    void startDownload(const DownloadOptions& opts);
    void cancel();
    bool isBusy() const;

signals:
    void toolsInstallProgress(const QString& message);
    void toolsInstallFinished(bool ok, const QString& error);

    void infoReady(const VideoInfo& info);
    void infoError(const QString& error);

    void progressChanged(int percent, const QString& status, bool indeterminate);
    void downloadFinished(bool ok, const QString& message, const QString& outputDir);

private:
    enum class Stage {
        Idle,
        InstallingTools,
        FetchingInfo,
        Downloading,
        DownloadingForCut,
        ProbingCodec,
        ProbingCutSource,
        DetectingEncoder,
        Transcoding,
        CuttingLocal
    };

    void runProcess(const QString& program, const QStringList& args, Stage stage);
    void startNextInstallStep();
    void proceedAfterDownload();
    void startCodecProbe(const QString& filePath, Stage stage);
    void ensureEncoderThenRun(bool forCut);
    void startNextEncoderTest();
    void startUniversalTranscode(const QString& filePath);
    void startLocalCut(const QString& sourcePath, bool copyStream);
    bool isCodecUniversal(const QString& stderrText) const;
    void saveCachedEncoder(const QString& encoder);
    QString loadCachedEncoder() const;
    QString ffmpegCacheKey() const;

    static QStringList commonYtDlpArgs(const QString& cookiesPath);
    static QString mp4FormatSelector(const QString& quality);
    static QString sanitizeFileName(const QString& name);
    static QString formatTimeTag(const QString& time);
    static QString friendlyError(const QString& raw);
    static QString formatDuration(int totalSeconds);

    QProcess* m_process = nullptr;
    Stage m_stage = Stage::Idle;
    bool m_cancelled = false;

    DownloadOptions m_opts;
    QString m_stdoutBuf;
    QString m_stderrBuf;
    QString m_lastOutputPath;
    QString m_cutSourcePath;
    QString m_detectedTitle;
    QString m_cachedEncoder;
    QStringList m_encoderCandidates;
    int m_encoderTestIndex = 0;
    bool m_pendingEncoderForCut = false;
    int m_installStep = 0;
};