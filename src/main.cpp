#include "MainWindow.h"

#include <QApplication>
#include <QFont>
#include <QStyleFactory>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName("MediaDownloader");
    QCoreApplication::setApplicationName("MediaDownloader");

    if (QStyleFactory::keys().contains("Fusion", Qt::CaseInsensitive)) {
        app.setStyle("Fusion");
    }

#ifdef Q_OS_WIN
    app.setFont(QFont("Segoe UI", 10));
#endif

    MainWindow window;
    window.show();

    return app.exec();
}