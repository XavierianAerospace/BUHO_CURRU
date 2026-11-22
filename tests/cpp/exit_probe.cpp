// Proceso auxiliar de tst_session_exit (DAT-03).
//
// Reproduce el ciclo de vida de producción: main.cpp crea SensorManager con
// `new` y nunca lo destruye. Se usa el SensorManager real con los dobles de
// DataTopic y SerialReader (sin red ni puerto serie). Los datos van a
// BUHO_DATA_DIR, que fija la prueba.
//
//   buho_exit_probe            -> 3 tramas y QCoreApplication::quit() (cierre normal)
//   buho_exit_probe --crash    -> 3 tramas, 1,5 s de bucle de eventos y
//                                 std::_Exit(3) sin ninguna limpieza (cierre forzado)
#include "BuhoTestSupport.h"
#include "SensorManager.h"

#include <QCoreApplication>
#include <QTimer>

#include <cstdlib>
#include <cstring>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const bool crash = argc > 1 && std::strcmp(argv[1], "--crash") == 0;

    auto* bus = new TelemetryBus(&app);
    auto* manager = new SensorManager(bus);   // como en main.cpp, cierre en aboutToQuit
    for (int i = 0; i < 3; ++i)
        manager->processRawData(buho_test::frame17() + "\r\n");

    if (crash)
        QTimer::singleShot(1500, [] { std::_Exit(3); });
    else
        QTimer::singleShot(0, &app, &QCoreApplication::quit);
    return app.exec();
}
