#ifndef TELEMETRYV1_H
#define TELEMETRYV1_H

#include "core/telemetry/SensorData.h"

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QString>

// Contrato externo de telemetría v1 (Etapa 2, COM-03; ICD §5).
//
// Antes los consumidores recibían un CSV posicional de 15/17 campos sin
// versión, secuencia, hora de recepción ni latido, y cada uno lo parseaba a su
// manera (COD-04). v1: un objeto JSON por línea (UTF-8, terminado en '\n'):
//   hello            al conectarse: versión, campos y periodo del latido;
//   session_started  al empezar una sesión (o una reproducción);
//   telemetry        una muestra: sesión + seq, tiempos, modo, campos y calidad;
//   heartbeat        cada segundo: tasa, edad de la última muestra, clientes y
//                    mensajes descartados por cliente lento.
// Un dato ausente o inválido es null (nunca un valor inventado) y su calidad lo
// explica. Esquema: docs/05-Communication/schemas/telemetry-v1.schema.json.
namespace TelemetryV1 {

constexpr int kVersion = 1;

// "ok", "missing" (sin dato), "out_of_range" (inválido, no se publica su valor)
// o "suspect" (atípico: se publica con su valor).
QString fieldQuality(const SensorData& sample, SensorField field);

QJsonObject telemetryObject(const SensorData& sample, const QString& session);
// Estado del modo vuelo (FlightMonitor::toJson) con la envoltura del contrato.
QByteArray flight(QJsonObject state, const QString& session);

QByteArray telemetry(const SensorData& sample, const QString& session);
QByteArray hello(const QDateTime& nowUtc, int heartbeatMs);
QByteArray sessionStarted(const QString& session, bool replay, const QDateTime& nowUtc);
QByteArray heartbeat(const QDateTime& nowUtc, const QString& session, double rateHz, qint64 lastSampleAgeMs,
                     int clients, quint64 dropped);

// "2026-11-20T15:00:00.123Z"
QString isoUtc(qint64 msSinceEpoch);

} // namespace TelemetryV1

#endif // TELEMETRYV1_H
