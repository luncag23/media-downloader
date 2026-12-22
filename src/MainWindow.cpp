#include "MainWindow.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QDesktopServices>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkRequest>
#include <QPainter>
#include <QPen>
#include <QPalette>
#include <QPixmap>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStandardPaths>
#include <QTimeEdit>
#include <QUrl>
#include <QVBoxLayout>
#include <QVersionNumber>

namespace {
    constexpr auto kAppVersion = "1.5.0";
    constexpr auto kLatestReleaseApi = "https://api.github.com/repos/luncag23/media-downloader/releases/latest";

    // Generează și salvează bifa albă o singură dată pe disc.
    QString checkIconPath()
    {
        static QString cachedPath;
        if (!cachedPath.isEmpty() && QFileInfo::exists(cachedPath)) {
            return cachedPath;
        }
        const QString path = QDir::tempPath() + QStringLiteral("/md_check.png");
        if (!QFileInfo::exists(path)) {
            QPixmap pm(32, 32);
            pm.fill(Qt::transparent);
            QPainter painter(&pm);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(Qt::white, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.drawPolyline(QPolygonF{ QPointF(7, 17), QPointF(13, 23), QPointF(25, 10) });
            painter.end();
            pm.save(path);
        }
        cachedPath = path;
        return cachedPath;
    }
} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , m_downloader(new Downloader(this))
    , m_net(new QNetworkAccessManager(this))
{
    m_config = loadConfig();
    if (m_config.outputDir.trimmed().isEmpty()) {
        m_config.outputDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    }
    Downloader::cleanupTempFiles(m_config.outputDir);
    m_format = (m_config.format == QLatin1String("mp3")) ? QStringLiteral("mp3") : QStringLiteral("mp4");

    setWindowTitle(QStringLiteral("MediaDownloader v%1").arg(QLatin1String(kAppVersion)));
    resize(840, 760);

    setMinimumSize(780, 710);

    setMaximumSize(1180, 960);

    buildUi();
    applyTheme(m_config.darkMode);
    updateToolsBanner();

    connect(m_downloader, &Downloader::toolsInstallProgress, this, [this](const QString& msg) {
        m_toolsLabel->setText(msg);
        m_statusLabel->setText(msg);
        });

    connect(m_downloader, &Downloader::toolsInstallFinished, this, [this](bool ok, const QString& err) {
        setBusyUi(false);
        updateToolsBanner();
        if (ok) {
            m_statusLabel->setText(QStringLiteral("yt-dlp și FFmpeg au fost instalate."));
        }
        else {
            m_statusLabel->setText(err);
            QMessageBox::warning(this, QStringLiteral("Instalare eșuată"), err);
        }
        });

    connect(m_downloader, &Downloader::infoReady, this, [this](const VideoInfo& info) {
        setBusyUi(false);
        const QString key = m_urlEdit->text().trimmed();
        m_infoCache.insert(key, info);

        m_currentTitle = info.title;
        m_titleLabel->setText(info.title.isEmpty() ? QStringLiteral("Fără titlu") : info.title);
        QString meta = info.uploader;
        if (!info.durationText.isEmpty()) {
            meta += meta.isEmpty() ? info.durationText : QStringLiteral("  •  ") + info.durationText;
            m_endEdit->setTime(QTime(0, 0).addSecs(info.durationSeconds));
        }
        m_metaLabel->setText(meta);
        loadThumbnail(info.thumbnailUrl);
        m_statusLabel->setText(QStringLiteral("Informații încărcate."));
        });

    connect(m_downloader, &Downloader::infoError, this, [this](const QString& err) {
        setBusyUi(false);
        m_thumbLabel->setPixmap(QPixmap());
        m_thumbLabel->setText(QStringLiteral("Fără previzualizare"));
        m_statusLabel->setText(err);
        });

    connect(m_downloader, &Downloader::progressChanged, this, [this](int pct, const QString& status, bool indeterminate) {
        if (indeterminate) {
            m_progressBar->setRange(0, 0);
        }
        else {
            m_progressBar->setRange(0, 100);
            m_progressBar->setValue(pct);
        }
        m_statusLabel->setText(status);
        });

    connect(m_downloader, &Downloader::downloadFinished, this, [this](bool ok, const QString& msg, const QString&) {
        m_progressBar->setRange(0, 100);
        m_progressBar->setValue(ok ? 100 : 0);
        m_statusLabel->setText(msg);

        if (m_runningQueue && !m_queue.isEmpty()) {
            processNextInQueue();
            return;
        }

        m_runningQueue = false;
        setBusyUi(false);
        if (!ok) {
            QMessageBox::warning(this, QStringLiteral("Eroare la descărcare"), msg);
        }
        });

    checkForUpdates();
}

void MainWindow::buildUi()
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    setCentralWidget(scroll);

    auto* root = new QWidget(scroll);
    scroll->setWidget(root);

    auto* mainLayout = new QVBoxLayout(root);
    mainLayout->setContentsMargins(24, 20, 24, 20);
    mainLayout->setSpacing(14);

    // Header
    auto* header = new QHBoxLayout();
    auto* titleBox = new QVBoxLayout();
    auto* appTitle = new QLabel(QStringLiteral("MediaDownloader"), root);
    appTitle->setObjectName(QStringLiteral("appTitle"));
    auto* appSub = new QLabel(QStringLiteral("YouTube, Facebook, Instagram, TikTok — MP4 & MP3 universal"), root);
    appSub->setObjectName(QStringLiteral("appSubtitle"));
    titleBox->addWidget(appTitle);
    titleBox->addWidget(appSub);
    header->addLayout(titleBox, 1);

    m_updateLabel = new QLabel(root);
    m_updateLabel->setOpenExternalLinks(true);
    m_updateLabel->setVisible(false);
    header->addWidget(m_updateLabel);

    m_themeBtn = new QPushButton(m_config.darkMode ? QStringLiteral("Mod luminos") : QStringLiteral("Mod întunecat"), root);
    m_themeBtn->setObjectName(QStringLiteral("pillBtn"));
    m_themeBtn->setFixedHeight(34);
    connect(m_themeBtn, &QPushButton::clicked, this, &MainWindow::onThemeToggled);
    header->addWidget(m_themeBtn);
    mainLayout->addLayout(header);

    // Banner instrumente
    m_toolsBanner = new QFrame(root);
    m_toolsBanner->setObjectName(QStringLiteral("banner"));
    auto* bannerLayout = new QHBoxLayout(m_toolsBanner);
    bannerLayout->setContentsMargins(14, 10, 14, 10);
    m_toolsLabel = new QLabel(QStringLiteral("yt-dlp sau FFmpeg lipsește."), m_toolsBanner);
    m_installToolsBtn = new QPushButton(QStringLiteral("Instalează automat"), m_toolsBanner);
    m_installToolsBtn->setObjectName(QStringLiteral("primaryBtn"));
    m_installToolsBtn->setFixedHeight(32);
    connect(m_installToolsBtn, &QPushButton::clicked, this, &MainWindow::onInstallTools);
    bannerLayout->addWidget(m_toolsLabel, 1);
    bannerLayout->addWidget(m_installToolsBtn);
    mainLayout->addWidget(m_toolsBanner);

    // Card Link + Verifică
    auto* linkCard = new QFrame(root);
    linkCard->setObjectName(QStringLiteral("card"));
    auto* linkLayout = new QVBoxLayout(linkCard);
    linkLayout->setContentsMargins(16, 14, 16, 14);
    linkLayout->setSpacing(10);

    auto* urlRow = new QHBoxLayout();
    m_urlEdit = new QLineEdit(linkCard);
    m_urlEdit->setPlaceholderText(QStringLiteral("Lipește link-ul video sau playlist..."));
    m_urlEdit->setFixedHeight(38);
    connect(m_urlEdit, &QLineEdit::textChanged, this, [this]() { m_currentTitle.clear(); });
    m_pasteBtn = new QPushButton(QStringLiteral("Lipește"), linkCard);
    m_pasteBtn->setObjectName(QStringLiteral("pillBtn"));
    m_pasteBtn->setFixedHeight(38);
    m_infoBtn = new QPushButton(QStringLiteral("Verifică"), linkCard);
    m_infoBtn->setObjectName(QStringLiteral("pillBtn"));
    m_infoBtn->setFixedHeight(38);
    m_queueBtn = new QPushButton(QStringLiteral("+ Coadă"), linkCard);
    m_queueBtn->setObjectName(QStringLiteral("pillBtn"));
    m_queueBtn->setFixedHeight(38);
    connect(m_pasteBtn, &QPushButton::clicked, this, &MainWindow::onPasteUrl);
    connect(m_infoBtn, &QPushButton::clicked, this, &MainWindow::onFetchInfo);
    connect(m_queueBtn, &QPushButton::clicked, this, &MainWindow::onAddToQueue);
    urlRow->addWidget(m_urlEdit, 1);
    urlRow->addWidget(m_pasteBtn);
    urlRow->addWidget(m_infoBtn);
    urlRow->addWidget(m_queueBtn);
    linkLayout->addLayout(urlRow);

    auto* previewRow = new QHBoxLayout();
    previewRow->setSpacing(12);
    m_thumbLabel = new QLabel(QStringLiteral("Fără previzualizare"), linkCard);
    m_thumbLabel->setObjectName(QStringLiteral("thumbBox"));
    m_thumbLabel->setAlignment(Qt::AlignCenter);
    m_thumbLabel->setFixedSize(160, 90);
    previewRow->addWidget(m_thumbLabel);

    auto* metaCol = new QVBoxLayout();
    m_titleLabel = new QLabel(QStringLiteral("Introdu un link și apasă „Verifică”"), linkCard);
    m_titleLabel->setObjectName(QStringLiteral("videoTitle"));
    m_titleLabel->setWordWrap(true);
    m_metaLabel = new QLabel(linkCard);
    m_metaLabel->setObjectName(QStringLiteral("appSubtitle"));
    metaCol->addWidget(m_titleLabel);
    metaCol->addWidget(m_metaLabel);
    metaCol->addStretch();
    previewRow->addLayout(metaCol, 1);
    linkLayout->addLayout(previewRow);
    mainLayout->addWidget(linkCard);

    // Card Format & Salvare
    auto* optCard = new QFrame(root);
    optCard->setObjectName(QStringLiteral("card"));
    auto* optLayout = new QVBoxLayout(optCard);
    optLayout->setContentsMargins(16, 14, 16, 14);
    optLayout->setSpacing(10);

    auto* fmtRow = new QHBoxLayout();
    m_mp4Btn = new QPushButton(QStringLiteral("Video MP4"), optCard);
    m_mp3Btn = new QPushButton(QStringLiteral("Audio MP3"), optCard);
    m_mp4Btn->setCheckable(true);
    m_mp3Btn->setCheckable(true);
    m_mp4Btn->setFixedHeight(36);
    m_mp3Btn->setFixedHeight(36);
    m_mp4Btn->setObjectName(QStringLiteral("segBtn"));
    m_mp3Btn->setObjectName(QStringLiteral("segBtn"));
    connect(m_mp4Btn, &QPushButton::clicked, this, [this]() { onFormatChanged(QStringLiteral("mp4")); });
    connect(m_mp3Btn, &QPushButton::clicked, this, [this]() { onFormatChanged(QStringLiteral("mp3")); });

    m_qualityCombo = new QComboBox(optCard);
    m_qualityCombo->setFixedHeight(36);
    fmtRow->addWidget(m_mp4Btn);
    fmtRow->addWidget(m_mp3Btn);
    fmtRow->addSpacing(12);
    fmtRow->addWidget(m_qualityCombo, 1);
    optLayout->addLayout(fmtRow);

    auto* dirRow = new QHBoxLayout();
    m_outputEdit = new QLineEdit(m_config.outputDir, optCard);
    m_outputEdit->setFixedHeight(36);
    m_browseBtn = new QPushButton(QStringLiteral("Alege folder"), optCard);
    m_browseBtn->setObjectName(QStringLiteral("pillBtn"));
    m_browseBtn->setFixedHeight(36);
    m_resetDirBtn = new QPushButton(QStringLiteral("Downloads"), optCard);
    m_resetDirBtn->setObjectName(QStringLiteral("pillBtn"));
    m_resetDirBtn->setFixedHeight(36);
    connect(m_browseBtn, &QPushButton::clicked, this, &MainWindow::onBrowseOutput);
    connect(m_resetDirBtn, &QPushButton::clicked, this, &MainWindow::onResetDownloads);
    dirRow->addWidget(m_outputEdit, 1);
    dirRow->addWidget(m_browseBtn);
    dirRow->addWidget(m_resetDirBtn);
    optLayout->addLayout(dirRow);

    auto* extraRow = new QHBoxLayout();
    m_playlistCheck = new QCheckBox(QStringLiteral("Playlist complet"), optCard);
    m_subtitlesCheck = new QCheckBox(QStringLiteral("Subtitrări RO/EN"), optCard);
    m_cookiesEdit = new QLineEdit(m_config.cookiesPath, optCard);
    m_cookiesEdit->setPlaceholderText(QStringLiteral("cookies.txt (opțional)"));
    m_cookiesEdit->setFixedHeight(32);
    m_cookiesBtn = new QPushButton(QStringLiteral("Cookies"), optCard);
    m_cookiesBtn->setObjectName(QStringLiteral("pillBtn"));
    m_cookiesBtn->setFixedHeight(32);
    connect(m_cookiesBtn, &QPushButton::clicked, this, &MainWindow::onBrowseCookies);
    extraRow->addWidget(m_playlistCheck);
    extraRow->addWidget(m_subtitlesCheck);
    extraRow->addSpacing(8);
    extraRow->addWidget(m_cookiesEdit, 1);
    extraRow->addWidget(m_cookiesBtn);
    optLayout->addLayout(extraRow);

    auto* cutRow = new QHBoxLayout();
    m_cutCheck = new QCheckBox(QStringLiteral("Taie doar o secvență"), optCard);
    auto makeTimeEdit = [optCard](const QTime& value) {
        auto* edit = new QTimeEdit(value, optCard);
        edit->setDisplayFormat(QStringLiteral("HH:mm:ss"));
        edit->setButtonSymbols(QAbstractSpinBox::NoButtons);
        edit->setAlignment(Qt::AlignCenter);
        edit->setFixedSize(100, 32);
        return edit;
        };
    m_startEdit = makeTimeEdit(QTime(0, 0, 0));
    m_endEdit = makeTimeEdit(QTime(0, 1, 0));
    cutRow->addWidget(m_cutCheck);
    cutRow->addSpacing(8);
    cutRow->addWidget(new QLabel(QStringLiteral("Start:"), optCard));
    cutRow->addWidget(m_startEdit);
    cutRow->addWidget(new QLabel(QStringLiteral("Finish:"), optCard));
    cutRow->addWidget(m_endEdit);
    cutRow->addStretch();
    optLayout->addLayout(cutRow);

    mainLayout->addWidget(optCard);

    // Card Coadă
    auto* queueCard = new QFrame(root);
    queueCard->setObjectName(QStringLiteral("card"));
    auto* qLayout = new QVBoxLayout(queueCard);
    qLayout->setContentsMargins(16, 12, 16, 12);
    qLayout->setSpacing(8);

    auto* qHeader = new QHBoxLayout();
    qHeader->addWidget(new QLabel(QStringLiteral("Coadă descărcare"), queueCard), 1);
    m_removeQueueBtn = new QPushButton(QStringLiteral("Șterge selectat"), queueCard);
    m_removeQueueBtn->setObjectName(QStringLiteral("pillBtn"));
    m_removeQueueBtn->setFixedHeight(28);
    m_clearQueueBtn = new QPushButton(QStringLiteral("Golește"), queueCard);
    m_clearQueueBtn->setObjectName(QStringLiteral("pillBtn"));
    m_clearQueueBtn->setFixedHeight(28);
    connect(m_removeQueueBtn, &QPushButton::clicked, this, &MainWindow::onRemoveQueueItem);
    connect(m_clearQueueBtn, &QPushButton::clicked, this, &MainWindow::onClearQueue);
    qHeader->addWidget(m_removeQueueBtn);
    qHeader->addWidget(m_clearQueueBtn);
    qLayout->addLayout(qHeader);

    m_queueList = new QListWidget(queueCard);
    m_queueList->setFixedHeight(96);
    qLayout->addWidget(m_queueList);
    mainLayout->addWidget(queueCard);

    // Progres & Acțiuni
    m_progressBar = new QProgressBar(root);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setFixedHeight(10);
    m_progressBar->setTextVisible(false);
    mainLayout->addWidget(m_progressBar);

    auto* actionRow = new QHBoxLayout();
    m_statusLabel = new QLabel(QStringLiteral("Pregătit."), root);
    m_statusLabel->setObjectName(QStringLiteral("appSubtitle"));
    m_cancelBtn = new QPushButton(QStringLiteral("Anulează"), root);
    m_cancelBtn->setObjectName(QStringLiteral("pillBtn"));
    m_cancelBtn->setFixedHeight(40);
    m_cancelBtn->setEnabled(false);
    m_downloadBtn = new QPushButton(QStringLiteral("Descarcă"), root);
    m_downloadBtn->setObjectName(QStringLiteral("primaryBtn"));
    m_downloadBtn->setFixedHeight(40);
    m_downloadBtn->setMinimumWidth(140);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::onCancel);
    connect(m_downloadBtn, &QPushButton::clicked, this, &MainWindow::onDownloadNow);
    actionRow->addWidget(m_statusLabel, 1);
    actionRow->addWidget(m_cancelBtn);
    actionRow->addWidget(m_downloadBtn);
    mainLayout->addLayout(actionRow);

    onFormatChanged(m_format);
}

void MainWindow::applyTheme(bool dark)
{
    m_config.darkMode = dark;
    m_themeBtn->setText(dark ? QStringLiteral("Mod luminos") : QStringLiteral("Mod întunecat"));

    const QString bg = dark ? "#121614" : "#f3f5f4";
    const QString card = dark ? "#1a201d" : "#ffffff";
    const QString border = dark ? "#2c3531" : "#dde3e0";
    const QString text = dark ? "#e8eeeb" : "#17201b";
    const QString muted = dark ? "#94a39b" : "#64716a";
    const QString field = dark ? "#141917" : "#f9faf9";
    const QString hover = dark ? "#252e29" : "#edf1ef";
    const QString accent = dark ? "#2f9e62" : "#177a47";
    const QString accentHover = dark ? "#37b071" : "#126238";

    QPalette p;
    p.setColor(QPalette::Window, QColor(bg));
    p.setColor(QPalette::WindowText, QColor(text));
    p.setColor(QPalette::Base, QColor(field));
    p.setColor(QPalette::Text, QColor(text));
    p.setColor(QPalette::Button, QColor(card));
    p.setColor(QPalette::ButtonText, QColor(text));
    p.setColor(QPalette::PlaceholderText, QColor(muted));
    p.setColor(QPalette::Highlight, QColor(accent));
    p.setColor(QPalette::HighlightedText, Qt::white);
    qApp->setPalette(p);

    setStyleSheet(QStringLiteral(R"(
        QWidget { font-family: "Segoe UI"; font-size: 13px; color: %4; }
        QMainWindow, QScrollArea, QScrollArea > QWidget > QWidget { background: %1; }
        QLabel, QCheckBox { background: transparent; }
        QCheckBox { spacing: 8px; }
        QCheckBox::indicator {
            width: 16px; height: 16px; background: %6;
            border: 2px solid %5; border-radius: 4px;
        }
        QCheckBox::indicator:hover { border-color: %8; }
        QCheckBox::indicator:checked {
            background: %8; border-color: %8; image: url("%10");
        }

        #card, #banner { background: %2; border: 1px solid %3; border-radius: 12px; }
        #banner { border-left: 4px solid %8; }
        #appTitle { font-size: 22px; font-weight: 600; }
        #appSubtitle { color: %5; font-size: 12px; }
        #videoTitle { font-size: 15px; font-weight: 600; }
        #thumbBox { background: %6; border-radius: 8px; color: %5; }

        QLineEdit, QTimeEdit, QComboBox, QListWidget {
            background: %6; border: 1px solid %3; border-radius: 8px; padding: 2px 10px;
        }
        QLineEdit:focus, QTimeEdit:focus, QComboBox:focus { border-color: %8; }
        QComboBox::drop-down { border: none; width: 28px; }

        QPushButton {
            background: %2; border: 1px solid %3; border-radius: 8px;
            padding: 0 14px; min-height: 26px;
        }
        QPushButton:hover { background: %7; }
        QPushButton:disabled { color: %5; }
        #segBtn:checked, #primaryBtn {
            background: %8; border-color: %8; color: white; font-weight: 600;
        }
        #primaryBtn:hover { background: %9; }
        #primaryBtn:disabled { background: %3; border-color: %3; color: %5; }

        QProgressBar { background: %3; border: none; border-radius: 5px; }
        QProgressBar::chunk { background: %8; border-radius: 5px; }
    )").arg(bg, card, border, text, muted, field, hover, accent, accentHover, checkIconPath()));
}

void MainWindow::updateToolsBanner()
{
    m_toolsBanner->setVisible(!Downloader::toolsReady());
}

void MainWindow::onThemeToggled()
{
    applyTheme(!m_config.darkMode);
    saveCurrentConfig();
}

void MainWindow::onFormatChanged(const QString& format)
{
    m_format = format;
    const bool isMp3 = (format == QLatin1String("mp3"));
    m_mp4Btn->setChecked(!isMp3);
    m_mp3Btn->setChecked(isMp3);

    m_qualityCombo->clear();
    if (isMp3) {
        m_qualityCombo->addItem(QStringLiteral("320 kbps (cea mai bună)"), QStringLiteral("320"));
        m_qualityCombo->addItem(QStringLiteral("192 kbps (standard)"), QStringLiteral("192"));
        m_qualityCombo->addItem(QStringLiteral("128 kbps (compact)"), QStringLiteral("128"));
        const int idx = m_qualityCombo->findData(m_config.audioBitrate);
        if (idx >= 0) m_qualityCombo->setCurrentIndex(idx);
    }
    else {
        m_qualityCombo->addItem(QStringLiteral("Cea mai bună calitate"), QStringLiteral("best"));
        m_qualityCombo->addItem(QStringLiteral("1080p Full HD"), QStringLiteral("1080"));
        m_qualityCombo->addItem(QStringLiteral("720p HD"), QStringLiteral("720"));
        m_qualityCombo->addItem(QStringLiteral("480p SD"), QStringLiteral("480"));
        const int idx = m_qualityCombo->findData(m_config.videoQuality);
        if (idx >= 0) m_qualityCombo->setCurrentIndex(idx);
    }
    if (isVisible()) {
        saveCurrentConfig();
    }
}

void MainWindow::onBrowseOutput()
{
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Alege folderul de salvare"), m_outputEdit->text());
    if (!dir.isEmpty()) {
        m_outputEdit->setText(dir);
        saveCurrentConfig();
    }
}

void MainWindow::onResetDownloads()
{
    m_outputEdit->setText(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    saveCurrentConfig();
}

void MainWindow::onBrowseCookies()
{
    const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("Alege fișierul cookies.txt"), QString(), QStringLiteral("Text (*.txt);;Toate (*.*)"));
    if (!file.isEmpty()) {
        m_cookiesEdit->setText(file);
        saveCurrentConfig();
    }
}

void MainWindow::onPasteUrl()
{
    if (QClipboard* cb = QApplication::clipboard()) {
        const QString text = cb->text().trimmed();
        if (!text.isEmpty()) {
            m_urlEdit->setText(text);
            m_urlEdit->setFocus();
        }
    }
}

void MainWindow::onFetchInfo()
{
    const QString url = m_urlEdit->text().trimmed();
    if (url.isEmpty()) {
        return;
    }

    if (m_infoCache.contains(url)) {
        const VideoInfo& info = m_infoCache[url];
        m_currentTitle = info.title;
        m_titleLabel->setText(info.title.isEmpty() ? QStringLiteral("Fără titlu") : info.title);
        QString meta = info.uploader;
        if (!info.durationText.isEmpty()) {
            meta += meta.isEmpty() ? info.durationText : QStringLiteral("  •  ") + info.durationText;
            m_endEdit->setTime(QTime(0, 0).addSecs(info.durationSeconds));
        }
        m_metaLabel->setText(meta);
        loadThumbnail(info.thumbnailUrl);
        m_statusLabel->setText(QStringLiteral("Informații încărcate (din cache)."));
        return;
    }

    m_thumbLabel->setPixmap(QPixmap());
    m_thumbLabel->setText(QStringLiteral("Se încarcă..."));
    setBusyUi(true);
    m_statusLabel->setText(QStringLiteral("Se încarcă informațiile..."));
    m_downloader->fetchInfo(url, m_cookiesEdit->text().trimmed());
}

void MainWindow::loadThumbnail(const QString& url)
{
    if (m_thumbReply) {
        m_thumbReply->abort();
        m_thumbReply->deleteLater();
        m_thumbReply = nullptr;
    }

    m_thumbLabel->setPixmap(QPixmap());

    if (url.trimmed().isEmpty()) {
        m_thumbLabel->setText(QStringLiteral("Fără previzualizare"));
        return;
    }

    m_thumbLabel->setText(QStringLiteral("Se încarcă..."));

    QNetworkRequest req{ QUrl(url.trimmed()) };
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setRawHeader("User-Agent", "Mozilla/5.0");

    QNetworkReply* reply = m_net->get(req);
    m_thumbReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (reply != m_thumbReply) {
            reply->deleteLater();
            return;
        }
        bool loaded = false;
        if (reply->error() == QNetworkReply::NoError) {
            QPixmap pm;
            if (pm.loadFromData(reply->readAll())) {
                m_thumbLabel->setPixmap(pm.scaled(m_thumbLabel->size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
                m_thumbLabel->setText(QString());
                loaded = true;
            }
        }
        if (!loaded) {
            m_thumbLabel->setPixmap(QPixmap());
            m_thumbLabel->setText(QStringLiteral("Fără previzualizare"));
        }
        m_thumbReply = nullptr;
        reply->deleteLater();
        });
}

void MainWindow::checkForUpdates()
{
    QNetworkRequest req{ QUrl(QLatin1String(kLatestReleaseApi)) };
    req.setRawHeader("User-Agent", "MediaDownloader");
    QNetworkReply* reply = m_net->get(req);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) return;

        const QJsonObject release = QJsonDocument::fromJson(reply->readAll()).object();
        const QString tag = release.value(QStringLiteral("tag_name")).toString();
        const auto latest = QVersionNumber::fromString(tag.startsWith(QLatin1Char('v')) ? tag.mid(1) : tag);
        if (latest <= QVersionNumber::fromString(QLatin1String(kAppVersion))) return;

        QString url;
        const QJsonArray assets = release.value(QStringLiteral("assets")).toArray();
        for (const auto& asset : assets) {
            const QJsonObject obj = asset.toObject();
            if (obj.value(QStringLiteral("name")).toString() == QStringLiteral("MediaDownloader-Setup.exe")) {
                url = obj.value(QStringLiteral("browser_download_url")).toString();
            }
        }
        if (url.isEmpty() || m_downloader->isBusy()) return;

        const auto answer = QMessageBox::question(this, QStringLiteral("Actualizare"),
            QStringLiteral("Versiunea %1 este disponibilă. O instalezi acum?").arg(tag));
        if (answer == QMessageBox::Yes) {
            downloadUpdate(QUrl(url));
        }
        });
}

void MainWindow::downloadUpdate(const QUrl& url)
{
    centralWidget()->setEnabled(false);
    m_statusLabel->setText(QStringLiteral("Se descarcă actualizarea..."));

    QNetworkReply* reply = m_net->get(QNetworkRequest(url));
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (total > 0) m_progressBar->setValue(static_cast<int>(received * 100 / total));
        });
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        QFile file(QDir::tempPath() + QStringLiteral("/MediaDownloaderSetup.exe"));
        const QByteArray data = reply->readAll();
        const bool saved = reply->error() == QNetworkReply::NoError
            && file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
        file.close();

        if (saved && QProcess::startDetached(file.fileName(), { QStringLiteral("/SILENT") })) {
            qApp->quit();
            return;
        }
        centralWidget()->setEnabled(true);
        m_progressBar->setValue(0);
        m_statusLabel->setText(QStringLiteral("Actualizarea a eșuat."));
        });
}

DownloadOptions MainWindow::buildOptionsFromUi(const QString& urlOverride) const
{
    DownloadOptions opts;
    opts.url = urlOverride.isEmpty() ? m_urlEdit->text().trimmed() : urlOverride;
    opts.outputDir = m_outputEdit->text().trimmed();
    opts.format = m_format;
    opts.videoQuality = (m_format == QLatin1String("mp4")) ? m_qualityCombo->currentData().toString() : QStringLiteral("best");
    opts.audioBitrate = (m_format == QLatin1String("mp3")) ? m_qualityCombo->currentData().toString() : QStringLiteral("192");
    opts.cookiesPath = m_cookiesEdit->text().trimmed();
    opts.isPlaylist = m_playlistCheck->isChecked();
    opts.downloadSubtitles = m_subtitlesCheck->isChecked();
    opts.useCut = m_cutCheck->isChecked();
    opts.startTime = m_startEdit->time().toString(QStringLiteral("HH:mm:ss"));
    opts.endTime = m_endEdit->time().toString(QStringLiteral("HH:mm:ss"));
    opts.knownTitle = m_currentTitle;
    return opts;
}

void MainWindow::onAddToQueue()
{
    const QString url = m_urlEdit->text().trimmed();
    if (url.isEmpty()) {
        return;
    }
    const DownloadOptions opts = buildOptionsFromUi(url);
    m_queue.append(opts);
    const QString label = QStringLiteral("[%1] %2").arg(opts.format.toUpper(), m_currentTitle.isEmpty() ? url : m_currentTitle);
    m_queueList->addItem(label);
    m_statusLabel->setText(QStringLiteral("Adăugat în coadă (%1).").arg(m_queue.size()));
}

void MainWindow::onRemoveQueueItem()
{
    const int row = m_queueList->currentRow();
    if (row >= 0 && row < m_queue.size()) {
        m_queue.removeAt(row);
        delete m_queueList->takeItem(row);
    }
}

void MainWindow::onClearQueue()
{
    m_queue.clear();
    m_queueList->clear();
}

void MainWindow::onDownloadNow()
{
    saveCurrentConfig();
    if (!m_queue.isEmpty()) {
        m_runningQueue = true;
        setBusyUi(true);
        processNextInQueue();
        return;
    }

    const QString url = m_urlEdit->text().trimmed();
    if (url.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Link lipsă"), QStringLiteral("Introdu un link video înainte de a descărca."));
        return;
    }

    m_runningQueue = false;
    setBusyUi(true);
    m_downloader->startDownload(buildOptionsFromUi(url));
}

void MainWindow::processNextInQueue()
{
    if (m_queue.isEmpty()) {
        m_runningQueue = false;
        setBusyUi(false);
        return;
    }
    const DownloadOptions next = m_queue.takeFirst();
    delete m_queueList->takeItem(0);
    m_downloader->startDownload(next);
}

void MainWindow::onCancel()
{
    m_runningQueue = false;
    m_downloader->cancel();
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    setBusyUi(false);
    m_statusLabel->setText(QStringLiteral("Anulat."));
}

void MainWindow::onInstallTools()
{
    setBusyUi(true);
    m_downloader->installTools();
}

void MainWindow::saveCurrentConfig()
{
    m_config.outputDir = m_outputEdit->text().trimmed();
    m_config.format = m_format;
    if (m_format == QLatin1String("mp4")) {
        m_config.videoQuality = m_qualityCombo->currentData().toString();
    }
    else {
        m_config.audioBitrate = m_qualityCombo->currentData().toString();
    }
    m_config.cookiesPath = m_cookiesEdit->text().trimmed();
    saveConfig(m_config);
}

void MainWindow::setBusyUi(bool busy)
{
    m_downloadBtn->setEnabled(!busy);
    m_pasteBtn->setEnabled(!busy);
    m_infoBtn->setEnabled(!busy);
    m_queueBtn->setEnabled(!busy);
    m_installToolsBtn->setEnabled(!busy);
    m_cancelBtn->setEnabled(busy);
}