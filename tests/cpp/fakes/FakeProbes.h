// Registro de lo que SensorManager entrega a su borde de hardware (doble de
// prueba de SerialReader). Desde la Etapa 2 las publicaciones se observan en el
// TelemetryBus (ver BusRecorder) y DataTopic ya no necesita doble.
#pragma once

#include <QPair>
#include <QString>
#include <QVector>

namespace buho_test {

// Cada llamada a SerialReader::start(puerto, baudios).
QVector<QPair<QString, int>>& serialStartCalls();

inline void resetProbes()
{
    serialStartCalls().clear();
}

} // namespace buho_test
