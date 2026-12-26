#ifndef SENSORDATA_H
#define SENSORDATA_H

#include <QMetaType>
#include <QString>
#include <QStringList>

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <type_traits>

// Campos de la trama, en el orden en que llegan por el puerto serie.
enum class SensorField : int {
    Latitude = 0, Longitude, Date, UtcTime, Secs, Satellites, Hdop,
    Roll, Pitch, Yaw, Servo1, Servo2, Servo3, Servo4, AltDiff, Pressure, Temperature,
    Count
};

constexpr uint32_t fieldBit(SensorField f) { return 1u << static_cast<int>(f); }

// Estado del enlace y de la aviónica, de la trama ampliada de 21 campos (ICD §2.3).
// No son mediciones de vuelo: no pasan por las reglas de calidad ni van en la trama
// CSV del puerto 5000. Un valor que el firmware no envía queda «sin dato».
struct LinkData {
    // Etapa de recuperación que informa la aviónica.
    enum Deploy { DeployUnknown = -1, Safe = 0, Armed = 1, Drogue = 2, Main = 3, Failure = 4 };

    float batteryV = std::numeric_limits<float>::quiet_NaN();
    float rssiDbm = std::numeric_limits<float>::quiet_NaN();
    int deploy = DeployUnknown;
    int64_t packet = -1;          // contador de tramas enviadas; un salto son tramas perdidas

    bool any() const { return std::isfinite(batteryV) || std::isfinite(rssiDbm) || deploy >= 0 || packet >= 0; }
};

// Una muestra de telemetría.
//
// Desde la Etapa 1 los valores recibidos NUNCA se sustituyen (DAT-01/04/05/06):
//   - un valor ausente o desconocido es NaN (satélites: negativo); en texto, campo vacío;
//   - un valor imposible se conserva y se marca en invalidMask;
//   - un atípico estadístico se conserva y se marca en suspectMask.
struct SensorData {
    static constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    static constexpr float kNaNf = std::numeric_limits<float>::quiet_NaN();

    double latitude = kNaN;
    double longitude = kNaN;
    std::string date;
    std::string utc_time;
    float secs = kNaNf;
    int satellites = -1;          // < 0: sin dato
    float hdop = kNaNf;
    float Roll = kNaNf;
    float Pitch = kNaNf;
    float Yaw = kNaNf;
    float Servo1 = kNaNf;
    float Servo2 = kNaNf;
    float Servo3 = kNaNf;
    float Servo4 = kNaNf;
    float AltDiff = kNaNf;
    float pressure = kNaNf;       // opcional en la trama (15 campos: ausente)
    float temperature = kNaNf;    // opcional en la trama
    LinkData link;                // solo en la trama ampliada

    // Calidad (máscaras de bits por SensorField).
    uint32_t invalidMask = 0;   // valor fuera del rango físico: se guarda, no se publica
    uint32_t suspectMask = 0;   // dudoso (unión de los motivos siguientes): se guarda y se publica
    // Motivo de la sospecha (Etapa 3, DAT-15). suspectMask contiene siempre estas
    // tres; un campo dudoso sin ninguna de ellas viene de un archivo anterior a
    // la Etapa 3, que no guardaba el motivo.
    uint32_t rateMask = 0;      // |Δx|/Δt mayor que el máximo físico del campo
    uint32_t spikeMask = 0;     // pico según el filtro de Hampel
    uint32_t noFixMask = 0;     // posición con menos satélites de los necesarios

    // Recepción (DAT-07, DAT-09).
    uint64_t seq = 0;           // secuencia de recepción dentro de la sesión
    int64_t rxUtcMs = 0;        // hora UTC de recepción, ms desde 1970
    int64_t rxMonoNs = 0;       // reloj monótono desde el inicio de la sesión
    bool replayed = false;      // muestra de "Ver antiguos" (modo replay del contrato v1)

    bool isInvalid(SensorField f) const { return (invalidMask & fieldBit(f)) != 0; }
    bool isSuspect(SensorField f) const { return (suspectMask & fieldBit(f)) != 0; }

    // Valor numérico utilizable, o NaN si falta o es inválido.
    double numeric(SensorField f) const
    {
        return isInvalid(f) ? kNaN : stored(f);
    }

    // Valor recibido tal cual, también si es inválido; NaN si falta.
    double stored(SensorField f) const
    {
        switch (f) {
        case SensorField::Latitude: return latitude;
        case SensorField::Longitude: return longitude;
        case SensorField::Secs: return secs;
        case SensorField::Satellites: return satellites >= 0 ? double(satellites) : kNaN;
        case SensorField::Hdop: return hdop;
        case SensorField::Roll: return Roll;
        case SensorField::Pitch: return Pitch;
        case SensorField::Yaw: return Yaw;
        case SensorField::Servo1: return Servo1;
        case SensorField::Servo2: return Servo2;
        case SensorField::Servo3: return Servo3;
        case SensorField::Servo4: return Servo4;
        case SensorField::AltDiff: return AltDiff;
        case SensorField::Pressure: return pressure;
        case SensorField::Temperature: return temperature;
        case SensorField::Date:
        case SensorField::UtcTime:
        case SensorField::Count: break;
        }
        return kNaN;
    }

    // Nombre del campo en el formato v1 (samples.csv, columnas invalid/suspect).
    static const char* fieldName(SensorField f)
    {
        static const char* const names[] = {
            "lat", "lon", "gps_date", "gps_time", "t_rel_s", "sats", "hdop",
            "roll", "pitch", "yaw", "servo1", "servo2", "servo3", "servo4",
            "alt_rel_m", "press_hpa", "temp_c"};
        const int i = static_cast<int>(f);
        return (i >= 0 && i < static_cast<int>(SensorField::Count)) ? names[i] : "";
    }

    // Texto publicado por DataTopic (TCP 5000) y leído por las vistas: 17 campos,
    // lat/lon con 8 decimales y el resto con 2. Un campo vacío significa
    // "sin dato válido" (ausente o fuera de rango).
    QString serialize() const
    {
        QStringList fields;
        const auto num = [&](SensorField f, int decimals) {
            const double v = numeric(f);
            fields << (std::isfinite(v) ? QString::number(v, 'f', decimals) : QString());
        };
        num(SensorField::Latitude, 8);
        num(SensorField::Longitude, 8);
        fields << QString::fromStdString(date);
        fields << QString::fromStdString(utc_time);
        num(SensorField::Secs, 2);
        num(SensorField::Satellites, 0);
        for (SensorField f : {SensorField::Hdop, SensorField::Roll, SensorField::Pitch, SensorField::Yaw,
                              SensorField::Servo1, SensorField::Servo2, SensorField::Servo3,
                              SensorField::Servo4, SensorField::AltDiff, SensorField::Pressure,
                              SensorField::Temperature})
            num(f, 2);
        return fields.join(",");
    }

    // Lee el texto de serialize(). Un campo vacío queda "sin dato" (NaN; satélites
    // negativos). *ok es false si faltan campos o alguno no es numérico; nunca se
    // convierte un campo ilegible en 0.
    static SensorData deserialize(const QString& line, bool* ok = nullptr)
    {
        const QStringList v = line.split(',');
        SensorData s;
        bool good = v.size() >= 15;
        const auto field = [&](int i) { return i < v.size() ? v[i].trimmed() : QString(); };
        const auto number = [&](int i, auto& target) {
            const QString t = field(i);
            if (t.isEmpty())
                return;
            bool okNum = false;
            const double x = t.toDouble(&okNum);
            if (!okNum || !std::isfinite(x)) {
                good = false;
                return;
            }
            target = static_cast<std::remove_reference_t<decltype(target)>>(x);
        };
        number(0, s.latitude);
        number(1, s.longitude);
        s.date = field(2).toStdString();
        s.utc_time = field(3).toStdString();
        number(4, s.secs);
        {
            const QString t = field(5);
            bool okNum = false;
            const int n = t.toInt(&okNum);
            if (okNum)
                s.satellites = n;
            else if (!t.isEmpty())
                good = false;
        }
        number(6, s.hdop);
        number(7, s.Roll);
        number(8, s.Pitch);
        number(9, s.Yaw);
        number(10, s.Servo1);
        number(11, s.Servo2);
        number(12, s.Servo3);
        number(13, s.Servo4);
        number(14, s.AltDiff);
        number(15, s.pressure);
        number(16, s.temperature);
        if (ok)
            *ok = good;
        return s;
    }
};

Q_DECLARE_METATYPE(SensorData)

#endif
