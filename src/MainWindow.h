#pragma once

#include "Downloader.h"

#include <QMainWindow>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QProgressBar;
class QPushButton;
class QRadioButton;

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
    void onBrowseFolderClicked();
    void onDownloadClicked();
    void onCancelClicked();
    void onOpenFolderClicked();
    void onUpdateEngineClicked();

    void onInfoReady(const MediaInfo& info);
    void onProgressChanged(int percent, const QString& speed, const QString& eta);
    void onStatusChanged(const QString& message);
    void onDownloadFinished(bool success, const QString& message);
    void onUpdateFinished(bool success, const QString& message);
    void onToolsInstallFinished(bool success, const QString& message);
    void onErrorOccurred(const QString& message);

private:
    void setupUi();
    void applyConnections();
    void loadSettings();
    void refreshToolsBanner();
    void populateQualityCombo();
    void setControlsBusy(bool busy);
    void loadThumbnail(const QString& url);
    static QString formatDuration(int seconds);
    static int parseTimestampToSeconds(const QString& text);

    Downloader* m_downloader = nullptr;
    QNetworkAccessManager* m_network = nullptr;

    QLabel* m_warningLabel = nullptr;

    QLineEdit* m_urlEdit = nullptr;
    QPushButton* m_pasteBtn = nullptr;
    QPushButton* m_clearBtn = nullptr;
    QPushButton* m_checkBtn = nullptr;

    QLabel* m_thumbLabel = nullptr;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_metaLabel = nullptr;

    QRadioButton* m_mp4Radio = nullptr;
    QRadioButton* m_mp3Radio = nullptr;
    QComboBox* m_qualityCombo = nullptr;

    QCheckBox* m_sectionCheck = nullptr;
    QLineEdit* m_startEdit = nullptr;
    QLineEdit* m_endEdit = nullptr;

    QLineEdit* m_folderEdit = nullptr;
    QPushButton* m_browseBtn = nullptr;

    QProgressBar* m_progressBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_speedLabel = nullptr;

    QPushButton* m_downloadBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;
    QPushButton* m_openFolderBtn = nullptr;
    QPushButton* m_updateBtn = nullptr;

    bool m_loadingSettings = false;
};