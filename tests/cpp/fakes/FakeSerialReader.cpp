// Doble de prueba de SerialReader (Source_Files/SerialReader.cpp).
// Implementa la MISMA interfaz (Header_Files/SerialReader.h) sin tocar ningún
// puerto serie: registra los intentos de apertura y siempre "falla", como
// ocurre en un equipo sin el dispositivo conectado.
#include "infrastructure/serial/SerialReader.h"
#include "FakeProbes.h"

namespace buho_test {
QVector<QPair<QString, int>>& serialStartCalls()
{
    static QVector<QPair<QString, int>> calls;
    return calls;
}
} // namespace buho_test

SerialReader::SerialReader(QObject* parent) : QObject(parent), port_(nullptr) {}

bool SerialReader::start(const QString& portName, int baud)
{
    buho_test::serialStartCalls().append({portName, baud});
    return false;
}

void SerialReader::stop() {}

void SerialReader::onReadyRead() {}
