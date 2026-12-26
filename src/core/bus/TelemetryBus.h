#ifndef TELEMETRYBUS_H
#define TELEMETRYBUS_H

#include "core/telemetry/SensorData.h"

#include <QJsonObject>
#include <QObject>

// Bus de telemetría tipado (Etapa 2, ADR-0003; REN-04).
//
// Antes cada consumidor recibía el texto de DataTopic (QString) y lo volvía a
// parsear: tres parseos de la misma muestra en C++, con 2 decimales en los
// float. Ahora la adquisición publica la muestra ya validada y cada consumidor
// (gráficas 2D, vista 3D, publicador TCP) la recibe tal cual, con precisión
// completa. El bus no tiene estado propio ni es un singleton: lo crea la raíz
// de composición (main.cpp) y se inyecta.
class TelemetryBus : public QObject {
    Q_OBJECT

public:
    explicit TelemetryBus(QObject* parent = nullptr);

    // Publica una muestra aceptada (en vivo o reproducida desde archivo).
    void publish(const SensorData& sample);
    // La adquisición abrió una sesión en disco (manifest.json, session_id): se
    // anuncia antes de su primera muestra para que el contrato v1 use el mismo
    // identificador. Vacío: la sesión no se pudo guardar.
    void announceSession(const QString& sessionId);

    // Estado del modo vuelo (fase, máximos, estimación de caída) para el mapa: lo
    // calcula FlightMonitor y lo publica el contrato v1 como mensaje «flight».
    void publishFlight(const QJsonObject& flight);

signals:
    void samplePublished(const SensorData& sample);
    void sessionOpened(const QString& sessionId);
    void flightPublished(const QJsonObject& flight);
};

#endif // TELEMETRYBUS_H
