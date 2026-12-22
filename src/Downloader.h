#pragma once

#include <QObject>
#include <QProcess>
#include <QString>

struct MediaInfo {
    QString title;
    QString uploader;
    QString platform;
    QString thumbnailUrl;
    int durationSec = 0;
};

struct DownloadOptions {
    QString url;
    QString outputDir;
    QString format = "mp4";        // "mp4" sau "mp3"
    QString videoQuality = "best"; // "best", "1080", "720", "480"
    QString audioBitrate = "192";  // "128", "192", "320"

    bool useSection = false;
    QString sectionStart;          // ex. "00:00:30"
    QString sectionEnd;            // ex. "00:01:45"

    bool downloadPlaylist = false;
    bool embedSubtitles = false;
    QString cookiesPath;
};

class Downloader : public QObject {
    Q_OBJECT

public:
    explicit Downloader(QObject* parent = nullptr);
    ~Downloader() override;

    void refreshTools();

    QString ytDlpPath() const { return m_ytDlpPath; }
    QString ffmpegPath() const { return m_ffmpegPath; }
    bool hasYtDlp() const { return !m_ytDlpPath.isEmpty(); }
    bool hasFfmpeg() const { return !m_ffmpegPath.isEmpty(); }
    bool isBusy() const;

    void fetchInfo(const QString& url, const QString& cookiesPath = {});
    void startDownload(const DownloadOptions& options);
    void updateEngine();
    void installMissingTools();
    void cancel();

signals:
    void infoReady(const MediaInfo& info);
    void progressChanged(int percent, const QString& speed, const QString& eta);
    void processingChanged(bool active);
    void statusChanged(const QString& message);
    void downloadFinished(bool success, const QString& message);
    void updateFinished(bool success, const QString& message);
    void toolsInstallFinished(bool success, const QString& message);
    void errorOccurred(const QString& message);

private slots:
    void onReadyReadStdOut();
    void onReadyReadStdErr();
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onProcessError(QProcess::ProcessError error);

private:
    enum class Mode {
        Idle,
        FetchInfo,
        Download,
        CutLocal,
        Update,
        InstallTools
    };

    static QString findExecutable(const QString& baseName);
    static QString buildVideoFormatSelector(const QString& quality);
    static QString sanitizeFilename(const QString& name);
    static QString friendlyError(const QString& rawError);
    static QString stripAnsi(const QString& text);

    void processOutputLine(const QString& line);
    void handleFetchInfoFinished(int exitCode);
    void startLocalCut();
    void resetState();

    QProcess* m_process = nullptr;
    Mode m_mode = Mode::Idle;
    bool m_cancelled = false;
    bool m_isProcessing = false;

    QString m_ytDlpPath;
    QString m_ffmpegPath;

    DownloadOptions m_activeOptions;
    QString m_tempMediaPath;
    QString m_sourceTitle;
    QString m_finalMediaPath;

    QString m_stdoutBuffer;
    QString m_stdoutLineBuffer;
    QString m_stderrBuffer;
};