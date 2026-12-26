#include "core/telemetry/TelemetryParser.h"

#include <QList>

#include <climits>
#include <cmath>

namespace {

bool toNumber(const QByteArray& text, double& out)
{
    bool ok = false;
    const double x = text.trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(x))
        return false;
    out = x;
    return true;
}

bool toFloat(const QByteArray& text, float& out)
{
    double x = 0;
    if (!toNumber(text, x))
        return false;
    out = static_cast<float>(x);
    return true;
}

// Acepta "9" y también "9.0" (algunos firmwares formatean así); rechaza "9.5".
bool toCount(const QByteArray& text, int& out)
{
    bool ok = false;
    const int n = text.trimmed().toInt(&ok);
    if (ok) {
        out = n;
        return true;
    }
    double x = 0;
    if (!toNumber(text, x) || x != std::floor(x) || std::fabs(x) > INT_MAX)
        return false;
    out = static_cast<int>(x);
    return true;
}

// Los campos de enlace son informativos: uno vacío o ilegible queda sin dato, no
// descarta la posición ni la altura de la trama.
LinkData parseLink(const QList<QByteArray>& v)
{
    LinkData link;
    double x = 0;
    int n = 0;
    if (toNumber(v[17], x) && x >= 0 && x <= 100) link.batteryV = float(x);
    if (toNumber(v[18], x) && x >= -200 && x <= 50) link.rssiDbm = float(x);
    if (toCount(v[19], n) && n >= LinkData::Safe && n <= LinkData::Failure) link.deploy = n;
    if (toCount(v[20], n) && n >= 0) link.packet = n;
    return link;
}

} // namespace

quint16 telemetryCrc16(const QByteArray& bytes)
{
    quint16 crc = 0xFFFF;
    for (char c : bytes) {
        crc = quint16(crc ^ (quint16(quint8(c)) << 8));
        for (int i = 0; i < 8; ++i)
            crc = quint16((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
    }
    return crc;
}

ParseResult parseTelemetryLine(const QByteArray& rawLine, SensorData& out)
{
    QByteArray line = rawLine.trimmed();
    if (line.isEmpty())
        return {ParseStatus::Empty, -1, false};

    // Suma de verificación opcional: «...,21.50*A1B2».
    const int star = line.lastIndexOf('*');
    if (star >= 0) {
        bool ok = false;
        const uint sent = line.mid(star + 1).trimmed().toUInt(&ok, 16);
        line.truncate(star);
        if (!ok || sent != telemetryCrc16(line))
            return {ParseStatus::ChecksumError, -1, false};
    }

    // Prefijo opcional de emisor ("#ID:", "BUHO:") antes del primer campo
    // (ARQ-06). Antes solo lo toleraban la vista 2D y el mapa Python, y el
    // parser C++ rompía la latitud. La latitud nunca contiene ':'.
    const int colon = line.indexOf(':');
    const int comma = line.indexOf(',');
    if (colon >= 0 && (comma < 0 || colon < comma))
        line = line.mid(colon + 1).trimmed();

    const QList<QByteArray> v = line.split(',');
    if (v.size() < 15)
        return {ParseStatus::Incomplete, -1, false};

    SensorData s;
    const auto fail = [](int field) { return ParseResult{ParseStatus::ParseError, field, false}; };

    if (!toNumber(v[0], s.latitude)) return fail(0);
    if (!toNumber(v[1], s.longitude)) return fail(1);
    s.date = v[2].trimmed().toStdString();
    s.utc_time = v[3].trimmed().toStdString();
    if (!toFloat(v[4], s.secs)) return fail(4);
    if (!toCount(v[5], s.satellites)) return fail(5);
    if (!toFloat(v[6], s.hdop)) return fail(6);
    if (!toFloat(v[7], s.Roll)) return fail(7);
    if (!toFloat(v[8], s.Pitch)) return fail(8);
    if (!toFloat(v[9], s.Yaw)) return fail(9);
    if (!toFloat(v[10], s.Servo1)) return fail(10);
    if (!toFloat(v[11], s.Servo2)) return fail(11);
    if (!toFloat(v[12], s.Servo3)) return fail(12);
    if (!toFloat(v[13], s.Servo4)) return fail(13);
    if (!toFloat(v[14], s.AltDiff)) return fail(14);
    // Presión y temperatura: opcionales. Ausentes o vacías quedan como NaN (sin dato);
    // presentes pero ilegibles invalidan la línea.
    if (v.size() >= 17) {
        if (!v[15].trimmed().isEmpty() && !toFloat(v[15], s.pressure)) return fail(15);
        if (!v[16].trimmed().isEmpty() && !toFloat(v[16], s.temperature)) return fail(16);
    }

    if (v.size() == 21)
        s.link = parseLink(v);

    // Copiar solo las mediciones: seq y tiempos de recepción pertenecen al llamador.
    out.latitude = s.latitude;
    out.longitude = s.longitude;
    out.date = s.date;
    out.utc_time = s.utc_time;
    out.secs = s.secs;
    out.satellites = s.satellites;
    out.hdop = s.hdop;
    out.Roll = s.Roll;
    out.Pitch = s.Pitch;
    out.Yaw = s.Yaw;
    out.Servo1 = s.Servo1;
    out.Servo2 = s.Servo2;
    out.Servo3 = s.Servo3;
    out.Servo4 = s.Servo4;
    out.AltDiff = s.AltDiff;
    out.pressure = s.pressure;
    out.temperature = s.temperature;
    out.link = s.link;
    out.invalidMask = 0;
    out.suspectMask = 0;
    return {ParseStatus::Ok, -1, star >= 0};
}

const char* parseStatusName(ParseStatus status)
{
    switch (status) {
    case ParseStatus::Ok: return "ok";
    case ParseStatus::Empty: return "empty";
    case ParseStatus::Incomplete: return "incomplete";
    case ParseStatus::ParseError: return "parse_error";
    case ParseStatus::ChecksumError: return "crc_error";
    }
    return "unknown";
}
