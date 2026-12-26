#include "core/bus/TelemetryBus.h"

TelemetryBus::TelemetryBus(QObject* parent) : QObject(parent)
{
    // Necesario para entregar SensorData por conexiones encoladas (vistas) y,
    // más adelante, entre hilos.
    qRegisterMetaType<SensorData>("SensorData");
}

void TelemetryBus::publish(const SensorData& sample)
{
    emit samplePublished(sample);
}

void TelemetryBus::announceSession(const QString& sessionId)
{
    emit sessionOpened(sessionId);
}

void TelemetryBus::publishFlight(const QJsonObject& flight)
{
    emit flightPublished(flight);
}
