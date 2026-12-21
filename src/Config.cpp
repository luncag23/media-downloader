#include "Config.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

namespace {
    constexpr auto kOutputDirKey = "download/outputDir";
    constexpr auto kFormatKey = "download/format";
    constexpr auto kVideoQualityKey = "download/videoQuality";
    constexpr auto kAudioBitrateKey = "download/audioBitrate";

    QString defaultDownloadDir() {
        QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        if (dir.isEmpty()) {
            dir = QDir::homePath();
        }
        return QDir::toNativeSeparators(dir);
    }
} // namespace

QString Config::outputDir() {
    QSettings settings;
    const QString saved = settings.value(kOutputDirKey).toString();
    if (!saved.isEmpty() && QDir(saved).exists()) {
        return QDir::toNativeSeparators(saved);
    }
    return defaultDownloadDir();
}

void Config::setOutputDir(const QString& path) {
    QSettings settings;
    settings.setValue(kOutputDirKey, QDir::toNativeSeparators(path));
}

QString Config::format() {
    QSettings settings;
    const QString value = settings.value(kFormatKey, "mp4").toString().toLower();
    return (value == "mp3") ? "mp3" : "mp4";
}

void Config::setFormat(const QString& format) {
    QSettings settings;
    settings.setValue(kFormatKey, (format.toLower() == "mp3") ? "mp3" : "mp4");
}

QString Config::videoQuality() {
    QSettings settings;
    const QString value = settings.value(kVideoQualityKey, "best").toString();
    if (value == "1080" || value == "720" || value == "480") {
        return value;
    }
    return "best";
}

void Config::setVideoQuality(const QString& quality) {
    QSettings settings;
    settings.setValue(kVideoQualityKey, quality);
}

QString Config::audioBitrate() {
    QSettings settings;
    const QString value = settings.value(kAudioBitrateKey, "192").toString();
    if (value == "128" || value == "320") {
        return value;
    }
    return "192";
}

void Config::setAudioBitrate(const QString& bitrate) {
    QSettings settings;
    settings.setValue(kAudioBitrateKey, bitrate);
}