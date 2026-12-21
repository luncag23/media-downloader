#include "MainWindow.h"

#include <QApplication>
#include <QStyleFactory>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName("MediaDownloader");
    QCoreApplication::setApplicationName("MediaDownloader");

    if (QStyleFactory::keys().contains("Fusion", Qt::CaseInsensitive)) {
        app.setStyle("Fusion");
    }

    MainWindow window;
    window.show();

    return app.exec();
}