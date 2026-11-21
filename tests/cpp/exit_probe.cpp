// Proceso auxiliar de tst_session_exit.
//
// Reproduce el ciclo de vida de producción: main.cpp crea SensorManager (que
// contiene el DataCleaner) con `new` y nunca lo destruye, así que al salir de
// la aplicación el ofstream del CSV de sesión no se cierra.
//
//   buho_exit_probe            -> como producción (sin cerrar)
//   buho_exit_probe --close    -> control: reset() + delete antes de salir
#include "BuhoTestSupport.h"

#include <QCoreApplication>

#include <cstring>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const bool closeProperly = argc > 1 && std::strcmp(argv[1], "--close") == 0;

    auto* cleaner = new DataCleaner();
    for (int i = 0; i < 3; ++i)
        buho_test::cleanOne(*cleaner, buho_test::sample(i));

    if (closeProperly) {
        cleaner->reset();
        delete cleaner;
    }
    return 0;
}
