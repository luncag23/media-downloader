#pragma once

#include "Config.h"
#include "Downloader.h"

#include <QHash>
#include <QMainWindow>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QVector>

class QCheckBox;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;
class QTimeEdit;
class QUrl;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onThemeToggled();
    void onFormatChanged(const QString& format);
    void onBrowseOutput();
    void onResetDownloads();
    void onBrowseCookies();
    void onPasteUrl();
    void onFetchInfo();
    void onAddToQueue();
    void onDownloadNow();
    void onCancel();
    void onInstallTools();
    void onRemoveQueueItem();
    void onClearQueue();

private:
    void buildUi();
    void applyTheme(bool dark);
    void updateToolsBanner();
    void loadThumbnail(const QString& url);
    void checkForUpdates();
    void downloadUpdate(const QUrl& url);
    DownloadOptions buildOptionsFromUi(const QString& urlOverride = QString()) const;
    void processNextInQueue();
    void saveCurrentConfig();
    void setBusyUi(bool busy);

    AppConfig m_config;
    Downloader* m_downloader = nullptr;
    QNetworkAccessManager* m_net = nullptr;
    QPointer<QNetworkReply> m_thumbReply;
    QHash<QString, VideoInfo> m_infoCache;
    QVector<DownloadOptions> m_queue;
    bool m_runningQueue = false;
    QString m_currentTitle;

    // UI
    QFrame* m_toolsBanner = nullptr;
    QLabel* m_toolsLabel = nullptr;
    QPushButton* m_installToolsBtn = nullptr;

    QPushButton* m_themeBtn = nullptr;
    QLabel* m_updateLabel = nullptr;

    QLineEdit* m_urlEdit = nullptr;
    QPushButton* m_pasteBtn = nullptr;
    QPushButton* m_infoBtn = nullptr;
    QPushButton* m_queueBtn = nullptr;

    QLabel* m_thumbLabel = nullptr;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_metaLabel = nullptr;

    QPushButton* m_mp4Btn = nullptr;
    QPushButton* m_mp3Btn = nullptr;
    QComboBox* m_qualityCombo = nullptr;
    QLineEdit* m_outputEdit = nullptr;
    QPushButton* m_browseBtn = nullptr;
    QPushButton* m_resetDirBtn = nullptr;

    QCheckBox* m_playlistCheck = nullptr;
    QCheckBox* m_subtitlesCheck = nullptr;
    QLineEdit* m_cookiesEdit = nullptr;
    QPushButton* m_cookiesBtn = nullptr;

    QCheckBox* m_cutCheck = nullptr;
    QTimeEdit* m_startEdit = nullptr;
    QTimeEdit* m_endEdit = nullptr;

    QListWidget* m_queueList = nullptr;
    QPushButton* m_removeQueueBtn = nullptr;
    QPushButton* m_clearQueueBtn = nullptr;

    QProgressBar* m_progressBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPushButton* m_downloadBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;

    QString m_format = QStringLiteral("mp4");
};