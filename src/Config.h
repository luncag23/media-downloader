#pragma once

#include <QString>

class Config {
public:
    static QString outputDir();
    static void setOutputDir(const QString& path);

    static QString format(); // "mp4" sau "mp3"
    static void setFormat(const QString& format);

    static QString videoQuality(); // "best", "1080", "720", "480"
    static void setVideoQuality(const QString& quality);

    static QString audioBitrate(); // "128", "192", "320"
    static void setAudioBitrate(const QString& bitrate);

    static bool darkMode();
    static void setDarkMode(bool enabled);

    static QString cookiesPath();
    static void setCookiesPath(const QString& path);
};