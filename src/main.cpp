#include "Downloader.h"
#include "MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setStyle(QStringLiteral("Fusion"));
    app.setApplicationName(QStringLiteral("MediaDownloader"));
    app.setApplicationVersion(QStringLiteral("1.4.3"));
    app.setOrganizationName(QStringLiteral("luncag23"));
    // verificare

    Downloader::cleanupTempFiles();

    MainWindow window;
    window.show();

    return app.exec();
}