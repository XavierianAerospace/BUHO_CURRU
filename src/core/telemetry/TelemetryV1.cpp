#include "core/telemetry/TelemetryV1.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QTimeZone>

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <string>

namespace TelemetryV1 {

namespace {

struct FieldName {
    SensorField field;
    const char* name;   // mismos nombres que las columnas de samples.csv v1
};

const FieldName kScalars[] = {
    {SensorField::Latitude, "lat"},     {SensorField::Longitude, "lon"},
    {SensorField::Satellites, "sats"},  {SensorField::Hdop, "hdop"},
    {SensorField::Roll, "roll"},        {SensorField::Pitch, "pitch"},
    {SensorField::Yaw, "yaw"},          {SensorField::AltDiff, "alt_rel_m"},
    {SensorField::Pressure, "press_hpa"}, {SensorField::Temperature, "temp_c"},
};

const SensorField kServos[] = {SensorField::Servo1, SensorField::Servo2, SensorField::Servo3, SensorField::Servo4};

QByteArray line(const QJsonObject& object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

bool storedAsFloat(SensorField f)
{
    return f != SensorField::Latitude && f != SensorField::Longitude && f != SensorField::Satellites;
}

// Valor publicable o null: los inválidos no se publican (DAT-04). Los campos que
// SensorData guarda como float se publican con su representación más corta
// (0.9, no 0.8999999761581421): el valor tal como llegó en la trama.
QJsonValue publishable(const SensorData& s, SensorField f)
{
    const double v = s.numeric(f);
    if (!std::isfinite(v))
        return QJsonValue(QJsonValue::Null);
    if (!storedAsFloat(f))
        return v;
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), float(v));
    return std::strtod(std::string(buffer, result.ptr).c_str(), nullptr);
}

QJsonValue gpsTime(const SensorData& s)
{
    if (s.date.empty() || s.utc_time.empty())
        return QJsonValue(QJsonValue::Null);
    return QString::fromStdString(s.date) + QLatin1Char('T') + QString::fromStdString(s.utc_time) + QLatin1Char('Z');
}

} // namespace

QString isoUtc(qint64 msSinceEpoch)
{
    return QDateTime::fromMSecsSinceEpoch(msSinceEpoch, QTimeZone(QTimeZone::UTC))
               .toString(QStringLiteral("yyyy-MM-dd'T'HH:mm:ss.zzz")) + QLatin1Char('Z');
}

QString fieldQuality(const SensorData& s, SensorField f)
{
    if (s.isInvalid(f))
        return QStringLiteral("out_of_range");
    if (!std::isfinite(s.numeric(f)))
        return QStringLiteral("missing");
    if (s.isSuspect(f))
        return QStringLiteral("suspect");
    return QStringLiteral("ok");
}

QJsonObject telemetryObject(const SensorData& s, const QString& session)
{
    QJsonObject fields;
    QJsonObject quality;
    for (const FieldName& f : kScalars) {
        fields.insert(QLatin1String(f.name), publishable(s, f.field));
        quality.insert(QLatin1String(f.name), fieldQuality(s, f.field));
    }
    QJsonArray servos;
    QJsonArray servoQuality;
    for (SensorField f : kServos) {
        servos.append(publishable(s, f));
        servoQuality.append(fieldQuality(s, f));
    }
    fields.insert(QStringLiteral("servo"), servos);
    quality.insert(QStringLiteral("servo"), servoQuality);

    QJsonObject message{
        {"v", kVersion},
        {"type", "telemetry"},
        {"session", session},
        {"seq", double(s.seq)},
        {"mode", s.replayed ? "replay" : "live"},
        // Sin hora de recepción (reproducción de un formato anterior a la Etapa 1):
        // null, nunca 1970-01-01 (Etapa 3).
        {"t_rx_utc", s.rxUtcMs != 0 ? QJsonValue(isoUtc(s.rxUtcMs)) : QJsonValue(QJsonValue::Null)},
        {"t_rx_mono_ns", double(s.rxMonoNs)},
        {"t_gps", gpsTime(s)},
        {"fields", fields},
        {"quality", quality},
    };
    // Campo añadido, compatible: solo con la trama ampliada (ICD §2.3).
    if (s.link.any()) {
        const auto number = [](float v) {
            return std::isfinite(v) ? QJsonValue(std::round(double(v) * 1000.0) / 1000.0) : QJsonValue(QJsonValue::Null);
        };
        message.insert(QStringLiteral("link"), QJsonObject{
            {"battery_v", number(s.link.batteryV)},
            {"rssi_dbm", number(s.link.rssiDbm)},
            {"deploy", s.link.deploy >= 0 ? QJsonValue(s.link.deploy) : QJsonValue(QJsonValue::Null)},
            {"packet", s.link.packet >= 0 ? QJsonValue(double(s.link.packet)) : QJsonValue(QJsonValue::Null)}});
    }
    return message;
}

QByteArray telemetry(const SensorData& s, const QString& session)
{
    return line(telemetryObject(s, session));
}

QByteArray flight(QJsonObject state, const QString& session)
{
    state.insert(QStringLiteral("v"), kVersion);
    state.insert(QStringLiteral("type"), QStringLiteral("flight"));
    state.insert(QStringLiteral("session"), session);
    return line(state);
}

QByteArray hello(const QDateTime& nowUtc, int heartbeatMs)
{
    QJsonArray names;
    for (const FieldName& f : kScalars)
        names.append(QLatin1String(f.name));
    names.append(QStringLiteral("servo"));
    return line(QJsonObject{
        {"v", kVersion},
        {"type", "hello"},
        {"server", "BUHO_CURRU"},
        {"t", isoUtc(nowUtc.toMSecsSinceEpoch())},
        {"fields", names},
        {"heartbeat_ms", heartbeatMs},
    });
}

QByteArray sessionStarted(const QString& session, bool replay, const QDateTime& nowUtc)
{
    return line(QJsonObject{
        {"v", kVersion},
        {"type", "session_started"},
        {"session", session},
        {"mode", replay ? "replay" : "live"},
        {"t", isoUtc(nowUtc.toMSecsSinceEpoch())},
    });
}

QByteArray heartbeat(const QDateTime& nowUtc, const QString& session, double rateHz, qint64 lastSampleAgeMs,
                     int clients, quint64 dropped)
{
    return line(QJsonObject{
        {"v", kVersion},
        {"type", "heartbeat"},
        {"t", isoUtc(nowUtc.toMSecsSinceEpoch())},
        {"session", session.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(session)},
        {"rate_hz", rateHz},
        {"last_sample_age_ms", lastSampleAgeMs < 0 ? QJsonValue(QJsonValue::Null) : QJsonValue(double(lastSampleAgeMs))},
        {"clients", clients},
        {"dropped", double(dropped)},
    });
}

} // namespace TelemetryV1
