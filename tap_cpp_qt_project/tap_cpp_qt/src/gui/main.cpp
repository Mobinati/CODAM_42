#include "main_window.h"
#include <QApplication>
#include <QGuiApplication>

int main(int argc, char *argv[])
{
    // Do not load settings from the desktop environment.
    QGuiApplication::setDesktopSettingsAware(false);

    // Use Qt's own style instead of the GTK style.
    qputenv("QT_STYLE_OVERRIDE", "Fusion");
    qputenv("QT_QPA_PLATFORMTHEME", "");

    QApplication app(argc, argv);

    MainWindow window;
    window.show();

    return app.exec();
}

// int main(int argc, char *argv[]) {
//     QApplication app(argc, argv);
//     MainWindow window;
//     window.show();
//     return app.exec();
// }