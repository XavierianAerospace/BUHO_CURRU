// Control del doble de prueba de SerialReader (tests/cpp/fakes/FakeSerialReader.cpp).
// Las publicaciones se observan en el TelemetryBus (BusRecorder).
//
// Desde la Etapa 2 el doble puede ejecutarse en el hilo de adquisición mientras la
// prueba lo consulta desde el hilo principal: todo el estado compartido está
// protegido (mutex o atómico).
#pragma once

#include <QByteArray>
#include <QPair>
#include <QPointer>
#include <QString>
#include <QVector>

#include <atomic>

class SerialReader;

namespace buho_test {

// Copia de las llamadas a SerialReader::start(puerto, baudios), en orden.
QVector<QPair<QString, int>> serialStartCalls();

// Resultado de start(): false (por defecto) = el puerto no existe, como en un
// equipo sin el dispositivo; true = se abre.
std::atomic<bool>& serialOpenSucceeds();

// Último SerialReader creado: permite emitir sus señales (dataReceived,
// lineTooLong, linkError) para simular el hardware. Se anula al destruirse.
QPointer<SerialReader> lastSerialReader();

// Lo escrito en el puerto (órdenes a la aviónica), en orden.
QVector<QByteArray> serialWrites();

void resetProbes();

} // namespace buho_test
