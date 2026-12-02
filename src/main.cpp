#include "MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("DinoRunDXEndless");
    app.setOrganizationName("DinoLab");

    dino::MainWindow window;
    window.show();
    return app.exec();
}
