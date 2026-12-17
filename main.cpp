#include "quasilab/ui/MainWindow.h"
#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("QuasiLab");
    app.setOrganizationName("QuasiLab");
    app.setApplicationVersion("0.1.0");

    QuasiLab::UI::MainWindow mainWindow;
    mainWindow.show();

    return app.exec();
}