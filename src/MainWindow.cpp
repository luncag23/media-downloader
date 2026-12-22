#include "MainWindow.h"
#include "Config.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>
#include <QVersionNumber>
#include <QWidget>

namespace {
    constexpr auto kAppVersion = "1.2.0";
    constexpr auto kLatestReleaseApi = "https://api.github.com/repos/luncag23/media-downloader/releases/latest";
} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
    m_downloader(new Downloader(this)),
    m_network(new QNetworkAccessManager(this)) {
    m_darkMode = Config::darkMode();
    setupUi();
    applyStyleSheet();
    applyConnections();
    loadSettings();
    refreshToolsBanner();
    updateQueueVisibility();

    if (!m_downloader->hasYtDlp() || !m_downloader->hasFfmpeg()) {
        m_warningLabel->setText("Se instalează automat componentele necesare (yt-dlp și FFmpeg). Te rog așteaptă...");
        m_warningLabel->setVisible(true);
        setControlsBusy(true);
        m_progressBar->setRange(0, 0);
        m_downloader->installMissingTools();
    }
    else {
        checkForAppUpdates();
    }
}

void MainWindow::setupUi() {
    setWindowTitle(QString("MediaDownloader v%1").arg(kAppVersion));
    resize(840, 760);
    setMinimumSize(780, 710);
    setMaximumSize(1180, 960);

    auto* central = new QWidget(this);
    central->setObjectName("rootWidget");
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);

    // Header
    auto* headerRow = new QHBoxLayout();
    auto* titleCol = new QVBoxLayout();
    titleCol->setSpacing(2);

    auto* appTitle = new QLabel("MediaDownloader", central);
    appTitle->setObjectName("appTitle");
    auto* appSubtitle = new QLabel("YouTube, Facebook, Instagram, TikTok  →  MP4 universal sau MP3", central);
    appSubtitle->setObjectName("appSubtitle");

    titleCol->addWidget(appTitle);
    titleCol->addWidget(appSubtitle);

    m_themeBtn = new QPushButton(m_darkMode ? "☀" : "☾", central);
    m_themeBtn->setObjectName("ghostBtn");
    m_themeBtn->setToolTip("Schimbă tema Light / Dark");
    m_themeBtn->setFixedSize(36, 34);
    m_themeBtn->setCursor(Qt::PointingHandCursor);

    m_updateBtn = new QPushButton("Actualizează motorul", central);
    m_updateBtn->setObjectName("ghostBtn");
    m_updateBtn->setFixedHeight(34);
    m_updateBtn->setCursor(Qt::PointingHandCursor);

    headerRow->addLayout(titleCol, 1);
    headerRow->addWidget(m_themeBtn, 0, Qt::AlignVCenter);
    headerRow->addSpacing(6);
    headerRow->addWidget(m_updateBtn, 0, Qt::AlignVCenter);
    root->addLayout(headerRow);

    // Banner update nou pe GitHub
    m_updateBanner = new QLabel(central);
    m_updateBanner->setObjectName("updateBanner");
    m_updateBanner->setOpenExternalLinks(true);
    m_updateBanner->setWordWrap(true);
    m_updateBanner->setVisible(false);
    root->addWidget(m_updateBanner);

    // Banner avertisment / instalare automată
    m_warningLabel = new QLabel(central);
    m_warningLabel->setObjectName("warningBanner");
    m_warningLabel->setWordWrap(true);
    m_warningLabel->setVisible(false);
    root->addWidget(m_warningLabel);

    // Card 1: Link
    auto* urlCard = new QFrame(central);
    urlCard->setObjectName("card");
    auto* urlCardLayout = new QVBoxLayout(urlCard);
    urlCardLayout->setContentsMargins(18, 14, 18, 14);
    urlCardLayout->setSpacing(8);

    auto* urlHeading = new QLabel("LINK VIDEO, PLAYLIST SAU AUDIO", urlCard);
    urlHeading->setObjectName("sectionLabel");

    auto* urlRow = new QHBoxLayout();
    urlRow->setSpacing(8);

    m_urlEdit = new QLineEdit(urlCard);
    m_urlEdit->setPlaceholderText("Lipește linkul aici (ex: https://www.youtube.com/watch?v=...)");
    m_urlEdit->setFixedHeight(40);

    m_pasteBtn = new QPushButton("Lipește", urlCard);
    m_pasteBtn->setObjectName("secondaryBtn");
    m_pasteBtn->setFixedHeight(40);
    m_pasteBtn->setCursor(Qt::PointingHandCursor);

    m_checkBtn = new QPushButton("Verifică", urlCard);
    m_checkBtn->setObjectName("accentBtn");
    m_checkBtn->setFixedHeight(40);
    m_checkBtn->setCursor(Qt::PointingHandCursor);

    m_clearBtn = new QPushButton("✕", urlCard);
    m_clearBtn->setObjectName("iconBtn");
    m_clearBtn->setToolTip("Șterge linkul");
    m_clearBtn->setFixedSize(40, 40);
    m_clearBtn->setCursor(Qt::PointingHandCursor);

    urlRow->addWidget(m_urlEdit, 1);
    urlRow->addWidget(m_pasteBtn);
    urlRow->addWidget(m_checkBtn);
    urlRow->addWidget(m_clearBtn);

    urlCardLayout->addWidget(urlHeading);
    urlCardLayout->addLayout(urlRow);
    root->addWidget(urlCard);

    // Card 2: Previzualizare
    auto* previewCard = new QFrame(central);
    previewCard->setObjectName("card");
    auto* previewLayout = new QHBoxLayout(previewCard);
    previewLayout->setContentsMargins(18, 14, 18, 14);
    previewLayout->setSpacing(16);

    m_thumbLabel = new QLabel("Fără previzualizare", previewCard);
    m_thumbLabel->setObjectName("thumbBox");
    m_thumbLabel->setFixedSize(176, 99);
    m_thumbLabel->setAlignment(Qt::AlignCenter);

    auto* infoCol = new QVBoxLayout();
    infoCol->setSpacing(6);

    m_titleLabel = new QLabel("Introdu un link și apasă „Verifică” pentru detalii.", previewCard);
    m_titleLabel->setObjectName("previewTitle");
    m_titleLabel->setWordWrap(true);

    auto* badgeRow = new QHBoxLayout();
    badgeRow->setSpacing(8);

    m_platformBadge = new QLabel("", previewCard);
    m_platformBadge->setObjectName("platformBadge");
    m_platformBadge->setVisible(false);

    m_metaLabel = new QLabel("Poți descărca direct sau poți adăuga mai multe linkuri în coadă.", previewCard);
    m_metaLabel->setObjectName("metaText");
    m_metaLabel->setWordWrap(true);

    badgeRow->addWidget(m_platformBadge);
    badgeRow->addWidget(m_metaLabel, 1);

    infoCol->addWidget(m_titleLabel);
    infoCol->addLayout(badgeRow);
    infoCol->addStretch();

    previewLayout->addWidget(m_thumbLabel);
    previewLayout->addLayout(infoCol, 1);
    root->addWidget(previewCard);

    // Card 3: Setări
    auto* settingsCard = new QFrame(central);
    settingsCard->setObjectName("card");
    auto* settingsLayout = new QVBoxLayout(settingsCard);
    settingsLayout->setContentsMargins(18, 14, 18, 14);
    settingsLayout->setSpacing(12);

    // Rând Format + Calitate
    auto* formatRow = new QHBoxLayout();
    formatRow->setSpacing(12);

    auto* formatSwitch = new QFrame(settingsCard);
    formatSwitch->setObjectName("segmentedBox");
    formatSwitch->setFixedHeight(42);
    auto* switchLayout = new QHBoxLayout(formatSwitch);
    switchLayout->setContentsMargins(4, 4, 4, 4);
    switchLayout->setSpacing(4);

    m_mp4Btn = new QPushButton("Video  MP4", formatSwitch);
    m_mp4Btn->setObjectName("segBtn");
    m_mp4Btn->setCheckable(true);
    m_mp4Btn->setFixedHeight(34);
    m_mp4Btn->setMinimumWidth(120);
    m_mp4Btn->setCursor(Qt::PointingHandCursor);

    m_mp3Btn = new QPushButton("Audio  MP3", formatSwitch);
    m_mp3Btn->setObjectName("segBtn");
    m_mp3Btn->setCheckable(true);
    m_mp3Btn->setFixedHeight(34);
    m_mp3Btn->setMinimumWidth(120);
    m_mp3Btn->setCursor(Qt::PointingHandCursor);

    m_formatGroup = new QButtonGroup(this);
    m_formatGroup->setExclusive(true);
    m_formatGroup->addButton(m_mp4Btn);
    m_formatGroup->addButton(m_mp3Btn);

    switchLayout->addWidget(m_mp4Btn);
    switchLayout->addWidget(m_mp3Btn);

    auto* qualityLabel = new QLabel("Calitate:", settingsCard);
    qualityLabel->setObjectName("fieldLabel");
    m_qualityCombo = new QComboBox(settingsCard);
    m_qualityCombo->setMinimumWidth(220);
    m_qualityCombo->setFixedHeight(40);

    formatRow->addWidget(formatSwitch);
    formatRow->addStretch();
    formatRow->addWidget(qualityLabel);
    formatRow->addWidget(m_qualityCombo);
    settingsLayout->addLayout(formatRow);

    auto* sep1 = new QFrame(settingsCard);
    sep1->setObjectName("divider");
    sep1->setFrameShape(QFrame::HLine);
    settingsLayout->addWidget(sep1);

    // Rând Opțiuni extra (Playlist, Subtitrări, Cookies)
    auto* extraRow = new QHBoxLayout();
    extraRow->setSpacing(16);

    m_playlistCheck = new QCheckBox("Descarcă tot playlist-ul", settingsCard);
    m_playlistCheck->setCursor(Qt::PointingHandCursor);

    m_subtitlesCheck = new QCheckBox("Subtitrări RO/EN", settingsCard);
    m_subtitlesCheck->setCursor(Qt::PointingHandCursor);

    m_cookiesBtn = new QPushButton("Cookies.txt (opțional)", settingsCard);
    m_cookiesBtn->setObjectName("secondaryBtn");
    m_cookiesBtn->setFixedHeight(32);
    m_cookiesBtn->setCursor(Qt::PointingHandCursor);

    m_clearCookiesBtn = new QPushButton("✕", settingsCard);
    m_clearCookiesBtn->setObjectName("iconBtn");
    m_clearCookiesBtn->setToolTip("Elimină fișierul cookies.txt");
    m_clearCookiesBtn->setFixedSize(32, 32);
    m_clearCookiesBtn->setVisible(false);
    m_clearCookiesBtn->setCursor(Qt::PointingHandCursor);

    extraRow->addWidget(m_playlistCheck);
    extraRow->addWidget(m_subtitlesCheck);
    extraRow->addStretch();
    extraRow->addWidget(m_cookiesBtn);
    extraRow->addWidget(m_clearCookiesBtn);
    settingsLayout->addLayout(extraRow);

    auto* sep2 = new QFrame(settingsCard);
    sep2->setObjectName("divider");
    sep2->setFrameShape(QFrame::HLine);
    settingsLayout->addWidget(sep2);

    // Rând Secvență Start / Finish
    auto* sectionRow = new QHBoxLayout();
    sectionRow->setSpacing(10);

    m_sectionCheck = new QCheckBox("Taie doar o secvență", settingsCard);
    m_sectionCheck->setCursor(Qt::PointingHandCursor);

    auto* startLabel = new QLabel("Start", settingsCard);
    startLabel->setObjectName("fieldLabel");
    m_startEdit = new QLineEdit(settingsCard);
    m_startEdit->setPlaceholderText("00:00:00");
    m_startEdit->setFixedSize(98, 36);
    m_startEdit->setAlignment(Qt::AlignCenter);
    m_startEdit->setEnabled(false);

    auto* arrowLabel = new QLabel("→", settingsCard);
    arrowLabel->setObjectName("metaText");

    auto* endLabel = new QLabel("Finish", settingsCard);
    endLabel->setObjectName("fieldLabel");
    m_endEdit = new QLineEdit(settingsCard);
    m_endEdit->setPlaceholderText("00:01:30");
    m_endEdit->setFixedSize(98, 36);
    m_endEdit->setAlignment(Qt::AlignCenter);
    m_endEdit->setEnabled(false);

    auto* hintLabel = new QLabel("MM:SS sau HH:MM:SS", settingsCard);
    hintLabel->setObjectName("hintText");

    sectionRow->addWidget(m_sectionCheck);
    sectionRow->addStretch();
    sectionRow->addWidget(startLabel);
    sectionRow->addWidget(m_startEdit);
    sectionRow->addWidget(arrowLabel);
    sectionRow->addWidget(endLabel);
    sectionRow->addWidget(m_endEdit);
    sectionRow->addSpacing(4);
    sectionRow->addWidget(hintLabel);
    settingsLayout->addLayout(sectionRow);

    auto* sep3 = new QFrame(settingsCard);
    sep3->setObjectName("divider");
    sep3->setFrameShape(QFrame::HLine);
    settingsLayout->addWidget(sep3);

    // Rând Folder salvare
    auto* folderRow = new QHBoxLayout();
    folderRow->setSpacing(8);

    auto* folderLabel = new QLabel("Salvează în:", settingsCard);
    folderLabel->setObjectName("fieldLabel");

    m_folderEdit = new QLineEdit(settingsCard);
    m_folderEdit->setReadOnly(true);
    m_folderEdit->setFixedHeight(36);

    m_defaultFolderBtn = new QPushButton("Downloads", settingsCard);
    m_defaultFolderBtn->setObjectName("secondaryBtn");
    m_defaultFolderBtn->setToolTip("Setează automat folderul implicit Downloads");
    m_defaultFolderBtn->setFixedHeight(36);
    m_defaultFolderBtn->setCursor(Qt::PointingHandCursor);

    m_browseBtn = new QPushButton("Alege", settingsCard);
    m_browseBtn->setObjectName("secondaryBtn");
    m_browseBtn->setFixedHeight(36);
    m_browseBtn->setCursor(Qt::PointingHandCursor);

    m_openFolderBtn = new QPushButton("Deschide", settingsCard);
    m_openFolderBtn->setObjectName("secondaryBtn");
    m_openFolderBtn->setFixedHeight(36);
    m_openFolderBtn->setCursor(Qt::PointingHandCursor);

    folderRow->addWidget(folderLabel);
    folderRow->addWidget(m_folderEdit, 1);
    folderRow->addWidget(m_defaultFolderBtn);
    folderRow->addWidget(m_browseBtn);
    folderRow->addWidget(m_openFolderBtn);
    settingsLayout->addLayout(folderRow);

    root->addWidget(settingsCard);

    // Card 4: Coadă de descărcări (vizibil când are elemente)
    m_queueCard = new QFrame(central);
    m_queueCard->setObjectName("card");
    auto* queueLayout = new QVBoxLayout(m_queueCard);
    queueLayout->setContentsMargins(18, 12, 18, 12);
    queueLayout->setSpacing(6);

    auto* queueHeader = new QHBoxLayout();
    m_queueTitle = new QLabel("COADĂ DE DESCĂRCĂRI (0)", m_queueCard);
    m_queueTitle->setObjectName("sectionLabel");
    m_clearQueueBtn = new QPushButton("Golește coada", m_queueCard);
    m_clearQueueBtn->setObjectName("ghostBtn");
    m_clearQueueBtn->setFixedHeight(26);
    m_clearQueueBtn->setCursor(Qt::PointingHandCursor);

    queueHeader->addWidget(m_queueTitle, 1);
    queueHeader->addWidget(m_clearQueueBtn);

    m_queueList = new QListWidget(m_queueCard);
    m_queueList->setObjectName("queueList");
    m_queueList->setMaximumHeight(88);

    queueLayout->addLayout(queueHeader);
    queueLayout->addWidget(m_queueList);
    root->addWidget(m_queueCard);

    root->addStretch(1);

    // Progres & status
    auto* statusRow = new QHBoxLayout();
    m_statusLabel = new QLabel("Gata de descărcare.", central);
    m_statusLabel->setObjectName("statusText");
    m_speedLabel = new QLabel("", central);
    m_speedLabel->setObjectName("metaText");

    statusRow->addWidget(m_statusLabel, 1);
    statusRow->addWidget(m_speedLabel);
    root->addLayout(statusRow);

    m_progressBar = new QProgressBar(central);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(false);
    m_progressBar->setFixedHeight(10);
    root->addWidget(m_progressBar);

    // Acțiuni principale
    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(10);

    m_addQueueBtn = new QPushButton("+ Coadă", central);
    m_addQueueBtn->setObjectName("secondaryBtn");
    m_addQueueBtn->setFixedHeight(44);
    m_addQueueBtn->setMinimumWidth(112);
    m_addQueueBtn->setCursor(Qt::PointingHandCursor);

    m_downloadBtn = new QPushButton("Descarcă", central);
    m_downloadBtn->setObjectName("primaryBtn");
    m_downloadBtn->setFixedHeight(44);
    m_downloadBtn->setCursor(Qt::PointingHandCursor);

    m_cancelBtn = new QPushButton("Anulează", central);
    m_cancelBtn->setObjectName("cancelBtn");
    m_cancelBtn->setFixedHeight(44);
    m_cancelBtn->setMinimumWidth(120);
    m_cancelBtn->setEnabled(false);
    m_cancelBtn->setCursor(Qt::PointingHandCursor);

    actionRow->addWidget(m_addQueueBtn);
    actionRow->addWidget(m_downloadBtn, 1);
    actionRow->addWidget(m_cancelBtn);
    root->addLayout(actionRow);

    setCentralWidget(central);
}

void MainWindow::applyStyleSheet() {
    if (m_darkMode) {
        setStyleSheet(R"(
            QWidget#rootWidget { background-color: #111418; color: #eef2f6; }
            QLabel#appTitle { font-size: 24px; font-weight: 700; color: #f8fafc; }
            QLabel#appSubtitle { font-size: 12px; color: #8c96a6; }
            QLabel#sectionLabel { font-size: 11px; font-weight: 700; color: #7e8899; letter-spacing: 0.7px; }
            QLabel#fieldLabel { font-size: 13px; font-weight: 500; color: #c7d0dc; }
            QLabel#metaText { font-size: 12px; color: #8c96a6; }
            QLabel#hintText { font-size: 11px; color: #687385; }
            QLabel#previewTitle { font-size: 15px; font-weight: 600; color: #f1f5f9; }
            QLabel#platformBadge { background-color: #163322; color: #4ade80; border: none; border-radius: 10px; padding: 3px 10px; font-size: 11px; font-weight: 600; }
            QLabel#statusText { font-size: 12px; font-weight: 500; color: #cbd5e1; }
            QLabel#warningBanner { background-color: #3a2314; color: #fed7aa; border: 1px solid #7c3f1d; border-radius: 14px; padding: 10px 14px; font-size: 12px; }
            QLabel#updateBanner { background-color: #163322; color: #bbf7d0; border: 1px solid #166534; border-radius: 14px; padding: 8px 14px; font-size: 12px; }
            QFrame#card { background-color: #191e25; border: 1px solid #262e39; border-radius: 18px; }
            QFrame#divider { background-color: #242b36; max-height: 1px; border: none; }
            QLabel#thumbBox { background-color: #111418; color: #6b7688; border: 1px solid #262e39; border-radius: 12px; font-size: 12px; }
            QLineEdit { background-color: #111418; color: #f1f5f9; border: 1px solid transparent; border-radius: 12px; padding: 4px 14px; font-size: 13px; selection-background-color: #16a34a; selection-color: #ffffff; }
            QLineEdit:hover { background-color: #141920; }
            QLineEdit:focus { background-color: #0e1217; border: 1.5px solid #22c55e; }
            QLineEdit:disabled { background-color: #151920; color: #596374; border: 1px solid #202631; }
            QComboBox { background-color: #111418; color: #e5e9f0; border: 1px solid #262e39; border-radius: 12px; padding: 2px 14px; font-size: 13px; font-weight: 500; }
            QComboBox:hover { border-color: #364152; }
            QComboBox::drop-down { border: none; width: 26px; }
            QComboBox QAbstractItemView { background-color: #191e25; color: #eef2f6; border: 1px solid #262e39; border-radius: 12px; padding: 4px; selection-background-color: #163322; selection-color: #4ade80; outline: 0; }
            QFrame#segmentedBox { background-color: #111418; border: none; border-radius: 17px; }
            QPushButton#segBtn { background-color: transparent; color: #8c96a6; border: none; border-radius: 14px; font-size: 13px; font-weight: 600; padding: 0px 14px; }
            QPushButton#segBtn:hover { color: #f1f5f9; }
            QPushButton#segBtn:checked { background-color: #252d39; color: #f8fafc; border: 1px solid #323c4c; }
            QCheckBox { color: #d6dce6; font-size: 13px; font-weight: 500; spacing: 8px; }
            QCheckBox::indicator { width: 17px; height: 17px; border-radius: 6px; border: 1.5px solid #414c5f; background-color: #111418; }
            QCheckBox::indicator:checked { background-color: #16a34a; border-color: #16a34a; }
            QListWidget#queueList { background-color: #111418; color: #cbd5e1; border: 1px solid #262e39; border-radius: 10px; padding: 4px; font-size: 12px; }
            QPushButton#primaryBtn { background-color: #16a34a; color: #ffffff; border: none; border-radius: 22px; font-size: 14px; font-weight: 600; padding: 0px 24px; }
            QPushButton#primaryBtn:hover { background-color: #15803d; }
            QPushButton#primaryBtn:pressed { background-color: #166534; }
            QPushButton#primaryBtn:disabled { background-color: #232a35; color: #5f697a; }
            QPushButton#accentBtn { background-color: #163322; color: #4ade80; border: none; border-radius: 18px; font-size: 13px; font-weight: 600; padding: 0px 18px; }
            QPushButton#accentBtn:hover { background-color: #1c422c; }
            QPushButton#accentBtn:disabled { background-color: #202631; color: #596374; }
            QPushButton#secondaryBtn, QPushButton#iconBtn { background-color: #232a35; color: #e2e8f0; border: none; border-radius: 18px; font-size: 13px; font-weight: 500; padding: 0px 14px; }
            QPushButton#secondaryBtn:hover, QPushButton#iconBtn:hover { background-color: #2d3644; }
            QPushButton#secondaryBtn:disabled, QPushButton#iconBtn:disabled { background-color: #191e25; color: #525b6b; }
            QPushButton#ghostBtn { background-color: #191e25; color: #c7d0dc; border: 1px solid #2c3543; border-radius: 16px; font-size: 12px; font-weight: 500; padding: 0px 12px; }
            QPushButton#ghostBtn:hover { background-color: #222933; border-color: #3d485b; }
            QPushButton#cancelBtn { background-color: #361d21; color: #fca5a5; border: none; border-radius: 22px; font-size: 13px; font-weight: 600; padding: 0px 20px; }
            QPushButton#cancelBtn:hover:enabled { background-color: #4a2429; }
            QPushButton#cancelBtn:disabled { background-color: #1c222b; color: #525b6b; }
            QProgressBar { background-color: #232a35; border: none; border-radius: 5px; }
            QProgressBar::chunk { background-color: #22c55e; border-radius: 5px; }
        )");
        return;
    }

    setStyleSheet(R"(
        QWidget#rootWidget { background-color: #f4f6fa; color: #111827; }
        QLabel#appTitle { font-size: 24px; font-weight: 700; color: #0f172a; }
        QLabel#appSubtitle { font-size: 12px; color: #6b7280; }
        QLabel#sectionLabel { font-size: 11px; font-weight: 700; color: #6b7280; letter-spacing: 0.7px; }
        QLabel#fieldLabel { font-size: 13px; font-weight: 500; color: #374151; }
        QLabel#metaText { font-size: 12px; color: #6b7280; }
        QLabel#hintText { font-size: 11px; color: #9ca3af; }
        QLabel#previewTitle { font-size: 15px; font-weight: 600; color: #111827; }
        QLabel#platformBadge { background-color: #dcfce7; color: #15803d; border: none; border-radius: 10px; padding: 3px 10px; font-size: 11px; font-weight: 600; }
        QLabel#statusText { font-size: 12px; font-weight: 500; color: #374151; }
        QLabel#warningBanner { background-color: #fff4e5; color: #9a4a00; border: 1px solid #ffd8a8; border-radius: 14px; padding: 10px 14px; font-size: 12px; }
        QLabel#updateBanner { background-color: #ecfdf5; color: #166534; border: 1px solid #bbf7d0; border-radius: 14px; padding: 8px 14px; font-size: 12px; }
        QFrame#card { background-color: #ffffff; border: 1px solid #e5e8ef; border-radius: 18px; }
        QFrame#divider { background-color: #eef0f5; max-height: 1px; border: none; }
        QLabel#thumbBox { background-color: #f1f3f7; color: #9ca3af; border: 1px solid #e5e8ef; border-radius: 12px; font-size: 12px; }
        QLineEdit { background-color: #f4f6fa; color: #111827; border: 1px solid transparent; border-radius: 12px; padding: 4px 14px; font-size: 13px; selection-background-color: #16a34a; selection-color: #ffffff; }
        QLineEdit:hover { background-color: #edf0f6; }
        QLineEdit:focus { background-color: #ffffff; border: 1.5px solid #16a34a; }
        QLineEdit:disabled { background-color: #f3f4f6; color: #9ca3af; border: 1px solid #ebedf2; }
        QComboBox { background-color: #f4f6fa; color: #111827; border: 1px solid #e5e8ef; border-radius: 12px; padding: 2px 14px; font-size: 13px; font-weight: 500; }
        QComboBox:hover { background-color: #edf0f6; }
        QComboBox::drop-down { border: none; width: 26px; }
        QComboBox QAbstractItemView { background-color: #ffffff; color: #111827; border: 1px solid #e5e8ef; border-radius: 12px; padding: 4px; selection-background-color: #dcfce7; selection-color: #15803d; outline: 0; }
        QFrame#segmentedBox { background-color: #edf0f5; border: none; border-radius: 17px; }
        QPushButton#segBtn { background-color: transparent; color: #6b7280; border: none; border-radius: 14px; font-size: 13px; font-weight: 600; padding: 0px 14px; }
        QPushButton#segBtn:hover { color: #111827; }
        QPushButton#segBtn:checked { background-color: #ffffff; color: #111827; border: 1px solid #e2e6ee; }
        QCheckBox { color: #1f2937; font-size: 13px; font-weight: 500; spacing: 8px; }
        QCheckBox::indicator { width: 17px; height: 17px; border-radius: 6px; border: 1.5px solid #cbd5e1; background-color: #ffffff; }
        QCheckBox::indicator:checked { background-color: #16a34a; border-color: #16a34a; }
        QListWidget#queueList { background-color: #f4f6fa; color: #374151; border: 1px solid #e5e8ef; border-radius: 10px; padding: 4px; font-size: 12px; }
        QPushButton#primaryBtn { background-color: #16a34a; color: #ffffff; border: none; border-radius: 22px; font-size: 14px; font-weight: 600; padding: 0px 24px; }
        QPushButton#primaryBtn:hover { background-color: #15803d; }
        QPushButton#primaryBtn:pressed { background-color: #166534; }
        QPushButton#primaryBtn:disabled { background-color: #e5e7eb; color: #9ca3af; }
        QPushButton#accentBtn { background-color: #dcfce7; color: #15803d; border: none; border-radius: 18px; font-size: 13px; font-weight: 600; padding: 0px 18px; }
        QPushButton#accentBtn:hover { background-color: #bbf7d0; }
        QPushButton#accentBtn:disabled { background-color: #f3f4f6; color: #9ca3af; }
        QPushButton#secondaryBtn, QPushButton#iconBtn { background-color: #f1f3f7; color: #1f2937; border: none; border-radius: 18px; font-size: 13px; font-weight: 500; padding: 0px 14px; }
        QPushButton#secondaryBtn:hover, QPushButton#iconBtn:hover { background-color: #e6e9f0; }
        QPushButton#secondaryBtn:disabled, QPushButton#iconBtn:disabled { background-color: #f3f4f6; color: #9ca3af; }
        QPushButton#ghostBtn { background-color: #ffffff; color: #374151; border: 1px solid #e5e8ef; border-radius: 16px; font-size: 12px; font-weight: 500; padding: 0px 12px; }
        QPushButton#ghostBtn:hover { background-color: #f8f9fc; border-color: #d1d5db; }
        QPushButton#cancelBtn { background-color: #feecec; color: #d92d20; border: none; border-radius: 22px; font-size: 13px; font-weight: 600; padding: 0px 20px; }
        QPushButton#cancelBtn:hover:enabled { background-color: #fcdcdc; }
        QPushButton#cancelBtn:disabled { background-color: #f1f3f7; color: #a0a8b5; }
        QProgressBar { background-color: #e6e9f0; border: none; border-radius: 5px; }
        QProgressBar::chunk { background-color: #16a34a; border-radius: 5px; }
    )");
}

void MainWindow::applyConnections() {
    connect(m_themeBtn, &QPushButton::clicked, this, &MainWindow::onToggleThemeClicked);
    connect(m_pasteBtn, &QPushButton::clicked, this, &MainWindow::onPasteClicked);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::onClearClicked);
    connect(m_checkBtn, &QPushButton::clicked, this, &MainWindow::onCheckClicked);
    connect(m_urlEdit, &QLineEdit::returnPressed, this, &MainWindow::onCheckClicked);

    connect(m_mp4Btn, &QPushButton::toggled, this, &MainWindow::onFormatChanged);
    connect(m_qualityCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onQualityChanged);
    connect(m_defaultFolderBtn, &QPushButton::clicked, this, &MainWindow::onResetDownloadsClicked);
    connect(m_browseBtn, &QPushButton::clicked, this, &MainWindow::onBrowseFolderClicked);
    connect(m_cookiesBtn, &QPushButton::clicked, this, &MainWindow::onCookiesClicked);
    connect(m_clearCookiesBtn, &QPushButton::clicked, this, &MainWindow::onClearCookiesClicked);

    connect(m_playlistCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (checked && m_sectionCheck->isChecked()) {
            m_sectionCheck->setChecked(false);
        }
        m_sectionCheck->setEnabled(!checked && m_downloadBtn->isEnabled());
        });

    connect(m_sectionCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_startEdit->setEnabled(checked && m_downloadBtn->isEnabled());
        m_endEdit->setEnabled(checked && m_downloadBtn->isEnabled());
        if (checked && m_startEdit->text().trimmed().isEmpty()) {
            m_startEdit->setText("00:00:00");
        }
        });

    connect(m_addQueueBtn, &QPushButton::clicked, this, &MainWindow::onAddToQueueClicked);
    connect(m_clearQueueBtn, &QPushButton::clicked, this, &MainWindow::onClearQueueClicked);
    connect(m_downloadBtn, &QPushButton::clicked, this, &MainWindow::onDownloadClicked);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::onCancelClicked);
    connect(m_openFolderBtn, &QPushButton::clicked, this, &MainWindow::onOpenFolderClicked);
    connect(m_updateBtn, &QPushButton::clicked, this, &MainWindow::onUpdateEngineClicked);

    connect(m_downloader, &Downloader::infoReady, this, &MainWindow::onInfoReady);
    connect(m_downloader, &Downloader::progressChanged, this, &MainWindow::onProgressChanged);
    connect(m_downloader, &Downloader::processingChanged, this, &MainWindow::onProcessingChanged);
    connect(m_downloader, &Downloader::statusChanged, this, &MainWindow::onStatusChanged);
    connect(m_downloader, &Downloader::downloadFinished, this, &MainWindow::onDownloadFinished);
    connect(m_downloader, &Downloader::updateFinished, this, &MainWindow::onUpdateFinished);
    connect(m_downloader, &Downloader::toolsInstallFinished, this, &MainWindow::onToolsInstallFinished);
    connect(m_downloader, &Downloader::errorOccurred, this, &MainWindow::onErrorOccurred);
}

void MainWindow::loadSettings() {
    m_loadingSettings = true;

    m_folderEdit->setText(Config::outputDir());
    m_cookiesPath = Config::cookiesPath();
    updateCookiesButton();

    if (Config::format() == "mp3") {
        m_mp3Btn->setChecked(true);
    }
    else {
        m_mp4Btn->setChecked(true);
    }
    populateQualityCombo();
    m_subtitlesCheck->setEnabled(m_mp4Btn->isChecked());

    m_loadingSettings = false;
}

void MainWindow::updateCookiesButton() {
    if (m_cookiesPath.isEmpty()) {
        m_cookiesBtn->setText("Cookies.txt (opțional)");
        m_clearCookiesBtn->setVisible(false);
    }
    else {
        m_cookiesBtn->setText("Cookies: " + QFileInfo(m_cookiesPath).fileName());
        m_clearCookiesBtn->setVisible(true);
    }
}

void MainWindow::updateQueueVisibility() {
    const int count = m_queue.size();
    m_queueTitle->setText(QString("COADĂ DE DESCĂRCĂRI (%1)").arg(count));
    m_queueCard->setVisible(count > 0);
}

void MainWindow::refreshToolsBanner() {
    m_downloader->refreshTools();

    QStringList missing;
    if (!m_downloader->hasYtDlp()) missing << "yt-dlp.exe";
    if (!m_downloader->hasFfmpeg()) missing << "ffmpeg.exe";

    if (missing.isEmpty()) {
        m_warningLabel->setVisible(false);
        return;
    }

    m_warningLabel->setText(
        QString("Lipsesc: %1. Repornește aplicația cu internet activ pentru instalare automată.")
        .arg(missing.join(" și "))
    );
    m_warningLabel->setVisible(true);
}

void MainWindow::populateQualityCombo() {
    m_qualityCombo->blockSignals(true);
    m_qualityCombo->clear();

    if (m_mp3Btn->isChecked()) {
        m_qualityCombo->addItem("192 kbps (recomandat)", "192");
        m_qualityCombo->addItem("320 kbps (calitate maximă)", "320");
        m_qualityCombo->addItem("128 kbps (fișier mic)", "128");
        const int idx = m_qualityCombo->findData(Config::audioBitrate());
        m_qualityCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    else {
        m_qualityCombo->addItem("Cea mai bună (compatibilă)", "best");
        m_qualityCombo->addItem("1080p Full HD", "1080");
        m_qualityCombo->addItem("720p HD", "720");
        m_qualityCombo->addItem("480p SD", "480");
        const int idx = m_qualityCombo->findData(Config::videoQuality());
        m_qualityCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }

    m_qualityCombo->blockSignals(false);
}

void MainWindow::setControlsBusy(bool busy) {
    m_urlEdit->setEnabled(!busy);
    m_pasteBtn->setEnabled(!busy);
    m_clearBtn->setEnabled(!busy);
    m_checkBtn->setEnabled(!busy);
    m_mp4Btn->setEnabled(!busy);
    m_mp3Btn->setEnabled(!busy);
    m_qualityCombo->setEnabled(!busy);
    m_playlistCheck->setEnabled(!busy);
    m_subtitlesCheck->setEnabled(!busy && m_mp4Btn->isChecked());
    m_sectionCheck->setEnabled(!busy && !m_playlistCheck->isChecked());
    m_startEdit->setEnabled(!busy && m_sectionCheck->isChecked() && !m_playlistCheck->isChecked());
    m_endEdit->setEnabled(!busy && m_sectionCheck->isChecked() && !m_playlistCheck->isChecked());
    m_defaultFolderBtn->setEnabled(!busy);
    m_browseBtn->setEnabled(!busy);
    m_cookiesBtn->setEnabled(!busy);
    m_clearCookiesBtn->setEnabled(!busy);
    m_addQueueBtn->setEnabled(!busy);
    m_downloadBtn->setEnabled(!busy);
    m_updateBtn->setEnabled(!busy);
    m_cancelBtn->setEnabled(busy);
}

bool MainWindow::buildOptionsFromUi(DownloadOptions& outOpts, bool showValidationWarning) {
    const QString url = m_urlEdit->text().trimmed();
    if (url.isEmpty()) {
        if (showValidationWarning) {
            QMessageBox::information(this, "Link lipsă", "Te rog introdu sau lipește un link.");
        }
        return false;
    }

    outOpts.url = url;
    outOpts.outputDir = m_folderEdit->text();
    outOpts.format = m_mp3Btn->isChecked() ? "mp3" : "mp4";
    if (outOpts.format == "mp3") {
        outOpts.audioBitrate = m_qualityCombo->currentData().toString();
    }
    else {
        outOpts.videoQuality = m_qualityCombo->currentData().toString();
        outOpts.embedSubtitles = m_subtitlesCheck->isChecked();
    }
    outOpts.downloadPlaylist = m_playlistCheck->isChecked();
    outOpts.cookiesPath = m_cookiesPath;

    if (m_sectionCheck->isChecked() && !outOpts.downloadPlaylist) {
        const QString startStr = m_startEdit->text().trimmed();
        const QString endStr = m_endEdit->text().trimmed();
        const int startSec = parseTimestampToSeconds(startStr);
        const int endSec = parseTimestampToSeconds(endStr);

        if (startSec < 0 || endSec < 0 || endSec <= startSec) {
            if (showValidationWarning) {
                QMessageBox::warning(
                    this,
                    "Secvență invalidă",
                    "Introdu timpi valizi (MM:SS sau HH:MM:SS), iar Finish trebuie să fie mai mare decât Start."
                );
            }
            return false;
        }
        outOpts.useSection = true;
        outOpts.sectionStart = startStr;
        outOpts.sectionEnd = endStr;
    }

    return true;
}

void MainWindow::onToggleThemeClicked() {
    m_darkMode = !m_darkMode;
    Config::setDarkMode(m_darkMode);
    m_themeBtn->setText(m_darkMode ? "☀" : "☾");
    applyStyleSheet();
}

void MainWindow::onPasteClicked() {
    const QString text = QApplication::clipboard()->text().trimmed();
    if (!text.isEmpty()) {
        m_urlEdit->setText(text);
    }
}

void MainWindow::onClearClicked() {
    m_urlEdit->clear();
    m_titleLabel->setText("Introdu un link și apasă „Verifică” pentru detalii.");
    m_platformBadge->clear();
    m_platformBadge->setVisible(false);
    m_metaLabel->setText("Poți descărca direct sau poți adăuga mai multe linkuri în coadă.");
    m_thumbLabel->setPixmap(QPixmap());
    m_thumbLabel->setText("Fără previzualizare");
    m_sectionCheck->setChecked(false);
    m_startEdit->clear();
    m_endEdit->clear();
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_statusLabel->setText("Gata de descărcare.");
    m_speedLabel->clear();
}

void MainWindow::onCheckClicked() {
    refreshToolsBanner();
    const QString url = m_urlEdit->text().trimmed();
    if (url.isEmpty()) {
        QMessageBox::information(this, "Link lipsă", "Te rog introdu sau lipește un link.");
        return;
    }

    setControlsBusy(true);
    m_speedLabel->clear();
    m_downloader->fetchInfo(url, m_cookiesPath);
}

void MainWindow::onFormatChanged() {
    if (m_loadingSettings) {
        return;
    }
    const bool isMp3 = m_mp3Btn->isChecked();
    Config::setFormat(isMp3 ? "mp3" : "mp4");
    m_subtitlesCheck->setEnabled(!isMp3 && m_downloadBtn->isEnabled());
    populateQualityCombo();
}

void MainWindow::onQualityChanged() {
    if (m_loadingSettings) {
        return;
    }
    const QString value = m_qualityCombo->currentData().toString();
    if (m_mp3Btn->isChecked()) {
        Config::setAudioBitrate(value);
    }
    else {
        Config::setVideoQuality(value);
    }
}

void MainWindow::onResetDownloadsClicked() {
    QString downloadsDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (downloadsDir.isEmpty()) {
        downloadsDir = QDir::homePath();
    }
    const QString nativePath = QDir::toNativeSeparators(downloadsDir);
    m_folderEdit->setText(nativePath);
    Config::setOutputDir(nativePath);
    m_statusLabel->setText("Locația a fost resetată la Downloads.");
}

void MainWindow::onBrowseFolderClicked() {
    const QString chosen = QFileDialog::getExistingDirectory(
        this,
        "Alege folderul de salvare",
        m_folderEdit->text()
    );
    if (!chosen.isEmpty()) {
        const QString nativePath = QDir::toNativeSeparators(chosen);
        m_folderEdit->setText(nativePath);
        Config::setOutputDir(nativePath);
    }
}

void MainWindow::onCookiesClicked() {
    const QString file = QFileDialog::getOpenFileName(
        this,
        "Selectează fișierul cookies.txt",
        QString(),
        "Cookies (*.txt);;Toate fișierele (*.*)"
    );
    if (!file.isEmpty()) {
        m_cookiesPath = QDir::toNativeSeparators(file);
        Config::setCookiesPath(m_cookiesPath);
        updateCookiesButton();
    }
}

void MainWindow::onClearCookiesClicked() {
    m_cookiesPath.clear();
    Config::setCookiesPath("");
    updateCookiesButton();
}

void MainWindow::onAddToQueueClicked() {
    DownloadOptions opts;
    if (!buildOptionsFromUi(opts, true)) {
        return;
    }

    m_queue.append(opts);
    const QString tag = opts.format.toUpper() + (opts.downloadPlaylist ? " [Playlist]" : "");
    m_queueList->addItem(QString("[%1] %2").arg(tag, opts.url));
    updateQueueVisibility();

    m_urlEdit->clear();
    m_sectionCheck->setChecked(false);
    m_startEdit->clear();
    m_endEdit->clear();
    m_statusLabel->setText(QString("Adăugat în coadă (%1 total).").arg(m_queue.size()));
}

void MainWindow::onClearQueueClicked() {
    m_queue.clear();
    m_queueList->clear();
    updateQueueVisibility();
}

void MainWindow::onDownloadClicked() {
    refreshToolsBanner();

    if (m_urlEdit->text().trimmed().isEmpty() && !m_queue.isEmpty()) {
        m_runningQueue = true;
        startNextFromQueue();
        return;
    }

    DownloadOptions opts;
    if (!buildOptionsFromUi(opts, true)) {
        return;
    }

    m_runningQueue = false;
    setControlsBusy(true);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_speedLabel->clear();
    m_downloader->startDownload(opts);
}

void MainWindow::startNextFromQueue() {
    if (m_queue.isEmpty()) {
        m_runningQueue = false;
        setControlsBusy(false);
        m_progressBar->setRange(0, 100);
        m_progressBar->setValue(100);
        m_speedLabel->clear();
        m_statusLabel->setText("Toate descărcările din coadă s-au finalizat!");
        QMessageBox::information(this, "Coadă finalizată", "Toate fișierele din coadă au fost descărcate.");
        return;
    }

    const DownloadOptions next = m_queue.takeFirst();
    if (m_queueList->count() > 0) {
        delete m_queueList->takeItem(0);
    }
    updateQueueVisibility();

    setControlsBusy(true);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_speedLabel->clear();
    m_downloader->startDownload(next);
}

void MainWindow::onCancelClicked() {
    m_runningQueue = false;
    m_downloader->cancel();
}

void MainWindow::onOpenFolderClicked() {
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_folderEdit->text()));
}

void MainWindow::onUpdateEngineClicked() {
    refreshToolsBanner();
    setControlsBusy(true);
    m_speedLabel->clear();
    m_downloader->updateEngine();
}

void MainWindow::onInfoReady(const MediaInfo& info) {
    setControlsBusy(false);

    m_titleLabel->setText(info.title.isEmpty() ? "Titlu necunoscut" : info.title);

    if (!info.platform.isEmpty()) {
        m_platformBadge->setText(info.platform);
        m_platformBadge->setVisible(true);
    }
    else {
        m_platformBadge->setVisible(false);
    }

    QStringList metaParts;
    if (info.durationSec > 0) {
        metaParts << formatDuration(info.durationSec);
        if (m_endEdit->text().trimmed().isEmpty()) {
            m_endEdit->setText(formatDuration(info.durationSec));
        }
    }
    if (!info.uploader.isEmpty()) {
        metaParts << info.uploader;
    }
    m_metaLabel->setText(metaParts.join("  •  "));

    if (!info.thumbnailUrl.isEmpty()) {
        loadThumbnail(info.thumbnailUrl);
    }
}

void MainWindow::loadThumbnail(const QString& url) {
    QNetworkReply* reply = m_network->get(QNetworkRequest(QUrl(url)));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            return;
        }
        QPixmap pixmap;
        if (pixmap.loadFromData(reply->readAll())) {
            m_thumbLabel->setText("");
            m_thumbLabel->setPixmap(
                pixmap.scaled(m_thumbLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)
            );
        }
        });
}

void MainWindow::checkForAppUpdates() {
    QNetworkRequest req{ QUrl(kLatestReleaseApi) };
    req.setRawHeader("User-Agent", "MediaDownloader");
    QNetworkReply* reply = m_network->get(req);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject()) {
            return;
        }
        const QJsonObject obj = doc.object();
        QString latestTag = obj.value("tag_name").toString().trimmed();
        const QString htmlUrl = obj.value("html_url").toString().trimmed();
        if (latestTag.startsWith('v', Qt::CaseInsensitive)) {
            latestTag = latestTag.mid(1);
        }

        const QVersionNumber currentVer = QVersionNumber::fromString(kAppVersion);
        const QVersionNumber latestVer = QVersionNumber::fromString(latestTag);

        if (latestVer > currentVer && !htmlUrl.isEmpty()) {
            m_updateBanner->setText(
                QString("Versiune nouă disponibilă: <b>v%1</b> (ai v%2). <a href=\"%3\">Descarcă de pe GitHub Releases</a>")
                .arg(latestTag, kAppVersion, htmlUrl)
            );
            m_updateBanner->setVisible(true);
        }
        });
}

void MainWindow::onProgressChanged(int percent, const QString& speed, const QString& eta) {
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(percent);

    QStringList details;
    details << QString("%1%").arg(percent);
    if (!speed.isEmpty() && speed != "NA") details << speed;
    if (!eta.isEmpty() && eta != "NA") details << ("ETA " + eta);
    m_speedLabel->setText(details.join("  •  "));
}

void MainWindow::onProcessingChanged(bool active) {
    if (active) {
        m_progressBar->setRange(0, 0);
        m_speedLabel->clear();
    }
    else {
        m_progressBar->setRange(0, 100);
    }
}

void MainWindow::onStatusChanged(const QString& message) {
    m_statusLabel->setText(message);
}

void MainWindow::onDownloadFinished(bool success, const QString& message) {
    m_progressBar->setRange(0, 100);
    m_speedLabel->clear();

    if (m_runningQueue && success) {
        startNextFromQueue();
        return;
    }

    m_runningQueue = false;
    setControlsBusy(false);

    if (success) {
        QMessageBox::information(this, "Finalizat", message);
    }
    else if (!message.contains("anulată", Qt::CaseInsensitive)) {
        QMessageBox::warning(this, "Eroare la descărcare", message);
    }
}

void MainWindow::onUpdateFinished(bool success, const QString& message) {
    m_progressBar->setRange(0, 100);
    setControlsBusy(false);
    if (success) {
        QMessageBox::information(this, "Actualizare yt-dlp", message);
    }
    else {
        QMessageBox::warning(this, "Eroare la actualizare", message);
    }
}

void MainWindow::onToolsInstallFinished(bool success, const QString& message) {
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(success ? 100 : 0);
    setControlsBusy(false);
    refreshToolsBanner();

    if (success) {
        m_progressBar->setValue(0);
        m_statusLabel->setText("Gata de descărcare!");
        checkForAppUpdates();
    }
    else {
        QMessageBox::warning(
            this,
            "Instalare automată eșuată",
            "Nu s-au putut descărca automat yt-dlp / FFmpeg:\n" + message
        );
    }
}

void MainWindow::onErrorOccurred(const QString& message) {
    m_progressBar->setRange(0, 100);
    setControlsBusy(false);
    m_statusLabel->setText("Eroare.");
    m_speedLabel->clear();
    QMessageBox::warning(this, "Atenție", message);
}

QString MainWindow::formatDuration(int seconds) {
    const int hrs = seconds / 3600;
    const int mins = (seconds % 3600) / 60;
    const int secs = seconds % 60;

    if (hrs > 0) {
        return QString("%1:%2:%3")
            .arg(hrs)
            .arg(mins, 2, 10, QChar('0'))
            .arg(secs, 2, 10, QChar('0'));
    }
    return QString("%1:%2")
        .arg(mins)
        .arg(secs, 2, 10, QChar('0'));
}

int MainWindow::parseTimestampToSeconds(const QString& text) {
    const QString clean = text.trimmed();
    if (clean.isEmpty()) {
        return -1;
    }

    const QStringList parts = clean.split(':');
    if (parts.size() < 1 || parts.size() > 3) {
        return -1;
    }

    int total = 0;
    for (int i = 0; i < parts.size(); ++i) {
        bool ok = false;
        const int value = parts[i].toInt(&ok);
        if (!ok || value < 0) {
            return -1;
        }
        if (parts.size() > 1 && i > 0 && value >= 60) {
            return -1;
        }
        total = total * 60 + value;
    }
    return total;
}