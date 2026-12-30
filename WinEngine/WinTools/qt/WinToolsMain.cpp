#include "WinToolsMainWindow.hpp"

#include <QApplication>
#include <QStyleFactory>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("WinTools");
    QApplication::setOrganizationName("WinEngine");
    QApplication::setStyle(QStyleFactory::create("Fusion"));

    win::tools::qt::WinToolsMainWindow window;
    window.show();
    return app.exec();
}
