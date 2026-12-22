#pragma once

#include "Downloader.h"

#include <QMainWindow>
#include <QVector>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QNetworkAccessManager;
class QProgressBar;
class QPushButton;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onPasteClicked();
    void onClearClicked();
    void onCheckClicked();
    void onFormatChanged();
    void onQualityChanged();
    void onToggleThemeClicked();
    void onResetDownloadsClicked();
    void onBrowseFolderClicked();
    void onCookiesClicked();
    void onClearCookiesClicked();
    void onAddToQueueClicked();
    void onClearQueueClicked();
    void onDownloadClicked();
    void onCancelClicked();
    void onOpenFolderClicked();
    void onUpdateEngineClicked();

    void onInfoReady(const MediaInfo& info);
    void onProgressChanged(int percent, const QString& speed, const QString& eta);
    void onProcessingChanged(bool active);
    void onStatusChanged(const QString& message);
    void onDownloadFinished(bool success, const QString& message);
    void onUpdateFinished(bool success, const QString& message);
    void onToolsInstallFinished(bool success, const QString& message);
    void onErrorOccurred(const QString& message);

private:
    void setupUi();
    void applyStyleSheet();
    void applyConnections();
    void loadSettings();
    void refreshToolsBanner();
    void populateQualityCombo();
    void setControlsBusy(bool busy);
    void updateCookiesButton();
    void updateQueueVisibility();
    void startNextFromQueue();
    bool buildOptionsFromUi(DownloadOptions& outOpts, bool showValidationWarning);
    void loadThumbnail(const QString& url);
    void checkForAppUpdates();
    static QString formatDuration(int seconds);
    static int parseTimestampToSeconds(const QString& text);

    Downloader* m_downloader = nullptr;
    QNetworkAccessManager* m_network = nullptr;

    QLabel* m_updateBanner = nullptr;
    QLabel* m_warningLabel = nullptr;

    QPushButton* m_themeBtn = nullptr;
    QPushButton* m_updateBtn = nullptr;

    QLineEdit* m_urlEdit = nullptr;
    QPushButton* m_pasteBtn = nullptr;
    QPushButton* m_clearBtn = nullptr;
    QPushButton* m_checkBtn = nullptr;

    QLabel* m_thumbLabel = nullptr;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_platformBadge = nullptr;
    QLabel* m_metaLabel = nullptr;

    QButtonGroup* m_formatGroup = nullptr;
    QPushButton* m_mp4Btn = nullptr;
    QPushButton* m_mp3Btn = nullptr;
    QComboBox* m_qualityCombo = nullptr;

    QCheckBox* m_playlistCheck = nullptr;
    QCheckBox* m_subtitlesCheck = nullptr;
    QCheckBox* m_sectionCheck = nullptr;
    QLineEdit* m_startEdit = nullptr;
    QLineEdit* m_endEdit = nullptr;

    QLineEdit* m_folderEdit = nullptr;
    QPushButton* m_defaultFolderBtn = nullptr;
    QPushButton* m_browseBtn = nullptr;
    QPushButton* m_openFolderBtn = nullptr;
    QPushButton* m_cookiesBtn = nullptr;
    QPushButton* m_clearCookiesBtn = nullptr;

    QFrame* m_queueCard = nullptr;
    QLabel* m_queueTitle = nullptr;
    QListWidget* m_queueList = nullptr;
    QPushButton* m_clearQueueBtn = nullptr;

    QProgressBar* m_progressBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_speedLabel = nullptr;

    QPushButton* m_addQueueBtn = nullptr;
    QPushButton* m_downloadBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;

    QVector<DownloadOptions> m_queue;
    bool m_runningQueue = false;
    bool m_loadingSettings = false;
    bool m_darkMode = false;
    QString m_cookiesPath;
};