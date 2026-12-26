// Doble de prueba de SerialReader (src/infrastructure/serial/SerialReader.cpp).
// Implementa la MISMA interfaz (src/infrastructure/serial/SerialReader.h) sin
// tocar ningún puerto serie: registra los intentos de apertura y, por defecto,
// "falla" como en un equipo sin el dispositivo conectado (ver FakeProbes.h).
#include "infrastructure/serial/SerialReader.h"
#include "FakeProbes.h"

#include <QMutex>
#include <QMutexLocker>

namespace {

QMutex g_mutex;
QVector<QPair<QString, int>> g_startCalls;
QVector<QByteArray> g_writes;
QPointer<SerialReader> g_lastReader;
std::atomic<bool> g_openSucceeds{false};
std::atomic<bool> g_open{false};

} // namespace

namespace buho_test {

QVector<QPair<QString, int>> serialStartCalls()
{
    QMutexLocker lock(&g_mutex);
    return g_startCalls;
}

std::atomic<bool>& serialOpenSucceeds() { return g_openSucceeds; }

QPointer<SerialReader> lastSerialReader()
{
    QMutexLocker lock(&g_mutex);
    return g_lastReader;
}

QVector<QByteArray> serialWrites()
{
    QMutexLocker lock(&g_mutex);
    return g_writes;
}

void resetProbes()
{
    QMutexLocker lock(&g_mutex);
    g_startCalls.clear();
    g_writes.clear();
    g_openSucceeds = false;
}

} // namespace buho_test

SerialReader::SerialReader(QObject* parent) : QObject(parent), port_(nullptr)
{
    QMutexLocker lock(&g_mutex);
    g_lastReader = this;
}

bool SerialReader::start(const QString& portName, int baud)
{
    {
        QMutexLocker lock(&g_mutex);
        g_startCalls.append({portName, baud});
    }
    g_open = g_openSucceeds.load();
    return g_open;
}

bool SerialReader::write(const QByteArray& bytes)
{
    if (!g_open || !writable_)
        return false;
    QMutexLocker lock(&g_mutex);
    g_writes.append(bytes);
    return true;
}

void SerialReader::stop() { g_open = false; }

bool SerialReader::isOpen() const { return g_open; }

QString SerialReader::errorString() const
{
    return g_open ? QString() : QStringLiteral("puerto de prueba no disponible");
}

void SerialReader::onReadyRead() {}

void SerialReader::onErrorOccurred(QSerialPort::SerialPortError) {}
