#include "MainWindow.h"
#include "Config.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
    m_downloader(new Downloader(this)),
    m_network(new QNetworkAccessManager(this)) {
    setupUi();
    applyConnections();
    loadSettings();
    refreshToolsBanner();

    if (!m_downloader->hasYtDlp() || !m_downloader->hasFfmpeg()) {
        m_warningLabel->setText("Se instalează automat componentele necesare (yt-dlp și FFmpeg). Te rog așteaptă...");
        m_warningLabel->setVisible(true);
        setControlsBusy(true);
        m_progressBar->setRange(0, 0); // Bară animată până la finalizare
        m_downloader->installMissingTools();
    }
}

void MainWindow::setupUi() {
    setWindowTitle("MediaDownloader");
    resize(720, 580);
    setMinimumSize(640, 520);

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);

    // Banner avertisment / instalare automată
    m_warningLabel = new QLabel(central);
    m_warningLabel->setWordWrap(true);
    m_warningLabel->setStyleSheet(
        "QLabel { background-color: #5a2a12; color: #ffd9b3; "
        "border: 1px solid #a04d24; border-radius: 6px; padding: 8px 10px; }"
    );
    m_warningLabel->setVisible(false);
    root->addWidget(m_warningLabel);

    // Zona URL
    auto* urlGroup = new QGroupBox("Link video / audio", central);
    auto* urlLayout = new QHBoxLayout(urlGroup);
    m_urlEdit = new QLineEdit(urlGroup);
    m_urlEdit->setPlaceholderText("Lipește linkul de pe YouTube, Facebook, Instagram, TikTok...");
    m_urlEdit->setClearButtonEnabled(false);

    m_pasteBtn = new QPushButton("Lipește", urlGroup);
    m_clearBtn = new QPushButton("Șterge", urlGroup);
    m_checkBtn = new QPushButton("Verifică", urlGroup);

    urlLayout->addWidget(m_urlEdit, 1);
    urlLayout->addWidget(m_pasteBtn);
    urlLayout->addWidget(m_clearBtn);
    urlLayout->addWidget(m_checkBtn);
    root->addWidget(urlGroup);

    // Zona Preview
    auto* previewGroup = new QGroupBox("Previzualizare", central);
    auto* previewLayout = new QHBoxLayout(previewGroup);
    previewLayout->setSpacing(14);

    m_thumbLabel = new QLabel("Fără previzualizare", previewGroup);
    m_thumbLabel->setFixedSize(176, 99);
    m_thumbLabel->setAlignment(Qt::AlignCenter);
    m_thumbLabel->setStyleSheet(
        "QLabel { background-color: #202020; color: #888888; "
        "border: 1px solid #3a3a3a; border-radius: 6px; }"
    );

    auto* infoLayout = new QVBoxLayout();
    m_titleLabel = new QLabel("Introdu un link și apasă „Verifică” sau direct „Descarcă”.", previewGroup);
    m_titleLabel->setWordWrap(true);
    QFont titleFont = m_titleLabel->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 1);
    m_titleLabel->setFont(titleFont);

    m_metaLabel = new QLabel("", previewGroup);
    m_metaLabel->setStyleSheet("QLabel { color: #b0b0b0; }");
    m_metaLabel->setWordWrap(true);

    infoLayout->addWidget(m_titleLabel);
    infoLayout->addWidget(m_metaLabel);
    infoLayout->addStretch();

    previewLayout->addWidget(m_thumbLabel);
    previewLayout->addLayout(infoLayout, 1);
    root->addWidget(previewGroup);

    // Opțiuni format & calitate
    auto* optionsGroup = new QGroupBox("Format și calitate", central);
    auto* optionsLayout = new QHBoxLayout(optionsGroup);
    optionsLayout->setSpacing(16);

    m_mp4Radio = new QRadioButton("Video (MP4 universal)", optionsGroup);
    m_mp3Radio = new QRadioButton("Audio (MP3)", optionsGroup);

    auto* qualityLabel = new QLabel("Calitate:", optionsGroup);
    m_qualityCombo = new QComboBox(optionsGroup);
    m_qualityCombo->setMinimumWidth(210);

    optionsLayout->addWidget(m_mp4Radio);
    optionsLayout->addWidget(m_mp3Radio);
    optionsLayout->addStretch();
    optionsLayout->addWidget(qualityLabel);
    optionsLayout->addWidget(m_qualityCombo);
    root->addWidget(optionsGroup);

    // Secvență (Start - Finish)
    auto* sectionGroup = new QGroupBox("Secvență (opțional)", central);
    auto* sectionLayout = new QHBoxLayout(sectionGroup);
    sectionLayout->setSpacing(12);

    m_sectionCheck = new QCheckBox("Descarcă doar o parte", sectionGroup);

    auto* startLabel = new QLabel("Start:", sectionGroup);
    m_startEdit = new QLineEdit(sectionGroup);
    m_startEdit->setPlaceholderText("00:00:00");
    m_startEdit->setMaximumWidth(110);
    m_startEdit->setEnabled(false);

    auto* endLabel = new QLabel("Finish:", sectionGroup);
    m_endEdit = new QLineEdit(sectionGroup);
    m_endEdit->setPlaceholderText("00:01:30");
    m_endEdit->setMaximumWidth(110);
    m_endEdit->setEnabled(false);

    auto* hintLabel = new QLabel("(MM:SS sau HH:MM:SS)", sectionGroup);
    hintLabel->setStyleSheet("QLabel { color: #9a9a9a; }");

    sectionLayout->addWidget(m_sectionCheck);
    sectionLayout->addSpacing(8);
    sectionLayout->addWidget(startLabel);
    sectionLayout->addWidget(m_startEdit);
    sectionLayout->addWidget(endLabel);
    sectionLayout->addWidget(m_endEdit);
    sectionLayout->addWidget(hintLabel);
    sectionLayout->addStretch();
    root->addWidget(sectionGroup);

    // Folder destinație
    auto* folderGroup = new QGroupBox("Folder destinație", central);
    auto* folderLayout = new QHBoxLayout(folderGroup);

    m_folderEdit = new QLineEdit(folderGroup);
    m_folderEdit->setReadOnly(true);
    m_browseBtn = new QPushButton("Alege folder", folderGroup);

    folderLayout->addWidget(m_folderEdit, 1);
    folderLayout->addWidget(m_browseBtn);
    root->addWidget(folderGroup);

    // Progres & status
    auto* progressLayout = new QVBoxLayout();
    progressLayout->setSpacing(6);

    m_progressBar = new QProgressBar(central);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(true);
    m_progressBar->setMinimumHeight(24);

    auto* statusRow = new QHBoxLayout();
    m_statusLabel = new QLabel("Gata.", central);
    m_speedLabel = new QLabel("", central);
    m_speedLabel->setStyleSheet("QLabel { color: #b0b0b0; }");

    statusRow->addWidget(m_statusLabel, 1);
    statusRow->addWidget(m_speedLabel);

    progressLayout->addWidget(m_progressBar);
    progressLayout->addLayout(statusRow);
    root->addLayout(progressLayout);

    // Butoane principale
    auto* buttonsRow = new QHBoxLayout();
    buttonsRow->setSpacing(10);

    m_downloadBtn = new QPushButton("Descarcă", central);
    m_downloadBtn->setMinimumHeight(36);
    m_downloadBtn->setMinimumWidth(130);
    m_downloadBtn->setStyleSheet(
        "QPushButton { background-color: #2d7d46; color: white; font-weight: bold; "
        "border-radius: 6px; padding: 6px 14px; }"
        "QPushButton:hover { background-color: #369454; }"
        "QPushButton:disabled { background-color: #3a3a3a; color: #888888; }"
    );

    m_cancelBtn = new QPushButton("Anulează", central);
    m_cancelBtn->setMinimumHeight(36);
    m_cancelBtn->setEnabled(false);

    m_openFolderBtn = new QPushButton("Deschide folderul", central);
    m_openFolderBtn->setMinimumHeight(36);

    m_updateBtn = new QPushButton("Actualizează motorul", central);
    m_updateBtn->setMinimumHeight(36);

    buttonsRow->addWidget(m_downloadBtn);
    buttonsRow->addWidget(m_cancelBtn);
    buttonsRow->addStretch();
    buttonsRow->addWidget(m_openFolderBtn);
    buttonsRow->addWidget(m_updateBtn);
    root->addLayout(buttonsRow);

    setCentralWidget(central);
}

void MainWindow::applyConnections() {
    connect(m_pasteBtn, &QPushButton::clicked, this, &MainWindow::onPasteClicked);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::onClearClicked);
    connect(m_checkBtn, &QPushButton::clicked, this, &MainWindow::onCheckClicked);
    connect(m_urlEdit, &QLineEdit::returnPressed, this, &MainWindow::onCheckClicked);

    connect(m_mp4Radio, &QRadioButton::toggled, this, &MainWindow::onFormatChanged);
    connect(m_qualityCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onQualityChanged);
    connect(m_browseBtn, &QPushButton::clicked, this, &MainWindow::onBrowseFolderClicked);

    connect(m_sectionCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_startEdit->setEnabled(checked && m_downloadBtn->isEnabled());
        m_endEdit->setEnabled(checked && m_downloadBtn->isEnabled());
        if (checked && m_startEdit->text().trimmed().isEmpty()) {
            m_startEdit->setText("00:00:00");
        }
        });

    connect(m_downloadBtn, &QPushButton::clicked, this, &MainWindow::onDownloadClicked);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::onCancelClicked);
    connect(m_openFolderBtn, &QPushButton::clicked, this, &MainWindow::onOpenFolderClicked);
    connect(m_updateBtn, &QPushButton::clicked, this, &MainWindow::onUpdateEngineClicked);

    connect(m_downloader, &Downloader::infoReady, this, &MainWindow::onInfoReady);
    connect(m_downloader, &Downloader::progressChanged, this, &MainWindow::onProgressChanged);
    connect(m_downloader, &Downloader::statusChanged, this, &MainWindow::onStatusChanged);
    connect(m_downloader, &Downloader::downloadFinished, this, &MainWindow::onDownloadFinished);
    connect(m_downloader, &Downloader::updateFinished, this, &MainWindow::onUpdateFinished);
    connect(m_downloader, &Downloader::toolsInstallFinished, this, &MainWindow::onToolsInstallFinished);
    connect(m_downloader, &Downloader::errorOccurred, this, &MainWindow::onErrorOccurred);
}

void MainWindow::loadSettings() {
    m_loadingSettings = true;

    m_folderEdit->setText(Config::outputDir());
    if (Config::format() == "mp3") {
        m_mp3Radio->setChecked(true);
    }
    else {
        m_mp4Radio->setChecked(true);
    }
    populateQualityCombo();

    m_loadingSettings = false;
}

void MainWindow::refreshToolsBanner() {
    m_downloader->refreshTools();

    QStringList missing;
    if (!m_downloader->hasYtDlp()) {
        missing << "yt-dlp.exe";
    }
    if (!m_downloader->hasFfmpeg()) {
        missing << "ffmpeg.exe";
    }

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

    if (m_mp3Radio->isChecked()) {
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
    m_mp4Radio->setEnabled(!busy);
    m_mp3Radio->setEnabled(!busy);
    m_qualityCombo->setEnabled(!busy);
    m_sectionCheck->setEnabled(!busy);
    m_startEdit->setEnabled(!busy && m_sectionCheck->isChecked());
    m_endEdit->setEnabled(!busy && m_sectionCheck->isChecked());
    m_browseBtn->setEnabled(!busy);
    m_downloadBtn->setEnabled(!busy);
    m_updateBtn->setEnabled(!busy);
    m_cancelBtn->setEnabled(busy);
}

void MainWindow::onPasteClicked() {
    const QString text = QApplication::clipboard()->text().trimmed();
    if (!text.isEmpty()) {
        m_urlEdit->setText(text);
    }
}

void MainWindow::onClearClicked() {
    m_urlEdit->clear();
    m_titleLabel->setText("Introdu un link și apasă „Verifică” sau direct „Descarcă”.");
    m_metaLabel->clear();
    m_thumbLabel->setPixmap(QPixmap());
    m_thumbLabel->setText("Fără previzualizare");
    m_sectionCheck->setChecked(false);
    m_startEdit->clear();
    m_endEdit->clear();
    m_progressBar->setValue(0);
    m_statusLabel->setText("Gata.");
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
    m_downloader->fetchInfo(url);
}

void MainWindow::onFormatChanged() {
    if (m_loadingSettings) {
        return;
    }
    Config::setFormat(m_mp3Radio->isChecked() ? "mp3" : "mp4");
    populateQualityCombo();
}

void MainWindow::onQualityChanged() {
    if (m_loadingSettings) {
        return;
    }
    const QString value = m_qualityCombo->currentData().toString();
    if (m_mp3Radio->isChecked()) {
        Config::setAudioBitrate(value);
    }
    else {
        Config::setVideoQuality(value);
    }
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

void MainWindow::onDownloadClicked() {
    refreshToolsBanner();
    const QString url = m_urlEdit->text().trimmed();
    if (url.isEmpty()) {
        QMessageBox::information(this, "Link lipsă", "Te rog introdu sau lipește un link.");
        return;
    }

    DownloadOptions opts;
    opts.url = url;
    opts.outputDir = m_folderEdit->text();
    opts.format = m_mp3Radio->isChecked() ? "mp3" : "mp4";
    if (opts.format == "mp3") {
        opts.audioBitrate = m_qualityCombo->currentData().toString();
    }
    else {
        opts.videoQuality = m_qualityCombo->currentData().toString();
    }

    if (m_sectionCheck->isChecked()) {
        const QString startStr = m_startEdit->text().trimmed();
        const QString endStr = m_endEdit->text().trimmed();
        const int startSec = parseTimestampToSeconds(startStr);
        const int endSec = parseTimestampToSeconds(endStr);

        if (startSec < 0 || endSec < 0 || endSec <= startSec) {
            QMessageBox::warning(
                this,
                "Secvență invalidă",
                "Introdu timpi valizi (MM:SS sau HH:MM:SS), iar Finish trebuie să fie mai mare decât Start."
            );
            return;
        }

        opts.useSection = true;
        opts.sectionStart = startStr;
        opts.sectionEnd = endStr;
    }

    setControlsBusy(true);
    m_progressBar->setValue(0);
    m_speedLabel->clear();
    m_downloader->startDownload(opts);
}

void MainWindow::onCancelClicked() {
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

    QStringList metaParts;
    if (!info.platform.isEmpty()) {
        metaParts << info.platform;
    }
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

void MainWindow::onProgressChanged(int percent, const QString& speed, const QString& eta) {
    m_progressBar->setValue(percent);

    QStringList details;
    if (!speed.isEmpty() && speed != "NA") {
        details << speed;
    }
    if (!eta.isEmpty() && eta != "NA") {
        details << ("ETA: " + eta);
    }
    m_speedLabel->setText(details.join("  |  "));
}

void MainWindow::onStatusChanged(const QString& message) {
    m_statusLabel->setText(message);
}

void MainWindow::onDownloadFinished(bool success, const QString& message) {
    setControlsBusy(false);
    m_speedLabel->clear();

    if (success) {
        QMessageBox::information(this, "Finalizat", message);
    }
    else if (!message.contains("anulată", Qt::CaseInsensitive)) {
        QMessageBox::warning(this, "Eroare la descărcare", message);
    }
}

void MainWindow::onUpdateFinished(bool success, const QString& message) {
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