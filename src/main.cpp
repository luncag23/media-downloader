#include "Downloader.h"
#include "MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setStyle(QStringLiteral("Fusion"));
    app.setApplicationName(QStringLiteral("MediaDownloader"));
    app.setApplicationVersion(QStringLiteral("1.4.1"));
    app.setOrganizationName(QStringLiteral("luncag23"));

    Downloader::cleanupTempFiles();

    MainWindow window;
    window.show();

    return app.exec();
}