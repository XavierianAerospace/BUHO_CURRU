#include "widget.h"
#include "Graph3DWindow.h"
#include "InicioWindow.h" 
#include "WindowManager.h"
#include "VideoSubsystem.h"

#include <QApplication>

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    // Nombre usado por QStandardPaths: los datos van a %LOCALAPPDATA%\BUHO_CURRU
    // (o a BUHO_DATA_DIR), no a rutas relativas al directorio de trabajo (ARQ-04).
    QCoreApplication::setApplicationName("BUHO_CURRU");

    InicioWindow inicio;
    inicio.resize(300, 150);
    inicio.show();

    QObject::connect(&inicio, &InicioWindow::iniciar, [&](bool abrir2D, bool abrir3D) {

        SensorManager* manager = new SensorManager();
        WindowManager::instance()->setSensorManager(manager);
        
        if (abrir2D) {
            Widget* w = new Widget(manager);
            w->resize(1280, 720);
            w->show();
        }

        if (abrir3D) {
            Graph3DWindow* g3d = new Graph3DWindow(manager);
            g3d->resize(1280, 720);
            g3d->show();
        }
    });

    return a.exec();
}
