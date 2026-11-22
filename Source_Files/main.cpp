#include "widget.h"
#include "Graph3DWindow.h"
#include "InicioWindow.h" 
#include "WindowManager.h"
#include "VideoSubsystem.h"
#include "core/bus/TelemetryBus.h"
#include "infrastructure/publish/DataTopic.h"

#include <QApplication>
#include <QProcess>
#include <QTimer>

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    // Nombre usado por QStandardPaths: los datos van a %LOCALAPPDATA%\BUHO_CURRU
    // (o a BUHO_DATA_DIR), no a rutas relativas al directorio de trabajo (ARQ-04).
    QCoreApplication::setApplicationName("BUHO_CURRU");

    InicioWindow inicio;
    inicio.resize(300, 150);
    inicio.show();

    QObject::connect(&inicio, &InicioWindow::iniciar, [&](bool abrir2D, bool abrir3D) {

        // Raíz de composición (Etapa 2, ADR-0001; ARQ-07): cada pieza se crea aquí
        // con propietario explícito (la aplicación) y se inyecta. El bus lleva las
        // muestras tipadas a las vistas y al publicador TCP para los visores Python.
        auto* bus = new TelemetryBus(&a);
        new DataTopic(bus, &a);   // 127.0.0.1:5000 (SEG-01)
        auto* manager = new SensorManager(bus, &a);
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

        if (!abrir2D && !abrir3D) {
            // "Solo mapa" (UI-03): no queda ninguna ventana Qt abierta y antes la
            // aplicación se cerraba, dejando el visor sin datos. Ahora sigue
            // adquiriendo y publicando, y termina cuando se cierra el visor.
            QApplication::setQuitOnLastWindowClosed(false);
            QProcess* visor = WindowManager::instance()->mapProcess();
            if (visor && visor->state() != QProcess::NotRunning) {
                QObject::connect(visor, &QProcess::finished, &a, &QCoreApplication::quit);
            } else {
                QTimer::singleShot(0, &a, &QCoreApplication::quit);
            }
        }
    });

    return a.exec();
}
