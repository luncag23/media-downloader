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

struct AppConfig {
    QString outputDir;
    QString format;
    QString videoQuality;
    QString audioBitrate;
    QString cookiesPath;
    bool darkMode = false;
};

inline AppConfig loadConfig()
{
    return { Config::outputDir(), Config::format(), Config::videoQuality(),
             Config::audioBitrate(), Config::cookiesPath(), Config::darkMode() };
}

inline void saveConfig(const AppConfig& c)
{
    Config::setOutputDir(c.outputDir);
    Config::setFormat(c.format);
    Config::setVideoQuality(c.videoQuality);
    Config::setAudioBitrate(c.audioBitrate);
    Config::setCookiesPath(c.cookiesPath);
    Config::setDarkMode(c.darkMode);
}