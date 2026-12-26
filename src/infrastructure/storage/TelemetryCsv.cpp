#include "infrastructure/storage/TelemetryCsv.h"

#include <QDateTime>
#include <QFile>
#include <QHash>
#include <QStringList>
#include <QTimeZone>

#include <charconv>
#include <cmath>
#include <cstdio>
#include <type_traits>

namespace TelemetryCsv {

const char kSamplesHeader[] =
    "seq,t_rx_utc,t_rx_mono_ns,gps_date,gps_time,t_rel_s,lat,lon,sats,hdop,roll,pitch,yaw,"
    "servo1,servo2,servo3,servo4,alt_rel_m,press_hpa,temp_c,invalid,suspect,quality";
const char kLinkColumns[] = ",batt_v,rssi_dbm,deploy,packet";
const char kRawLogHeader[] = "seq\tt_rx_utc\tt_rx_mono_ns\tstatus\tline";
const char kErrorLogHeader[] = "Latitud,Longitud,Fecha,HoraCompleta,Satélites,HDOP,ERROR";
const char kLegacy17Header[] =
    "Latitud,Longitud,Fecha,HoraUTC,Segundos,Satélites,HDOP,Roll,Pitch,Yaw,Servo1,Servo2,Servo3,Servo4,"
    "AltDiff,Presion,Temperatura";

namespace {

constexpr SensorField kNumericOrder[] = {
    SensorField::Secs, SensorField::Latitude, SensorField::Longitude, SensorField::Satellites,
    SensorField::Hdop, SensorField::Roll, SensorField::Pitch, SensorField::Yaw,
    SensorField::Servo1, SensorField::Servo2, SensorField::Servo3, SensorField::Servo4,
    SensorField::AltDiff, SensorField::Pressure, SensorField::Temperature};

template <typename T>
void appendNumber(std::string& out, T value)
{
    if constexpr (std::is_floating_point_v<T>) {
        if (!std::isfinite(value))
            return;   // vacío = sin dato
    }
    char buf[48];
    const auto res = std::to_chars(buf, buf + sizeof(buf), value);
    out.append(buf, res.ptr);
}

void appendText(std::string& out, const std::string& text)
{
    if (text.find_first_of(",\"\r\n") == std::string::npos) {
        out += text;
        return;
    }
    out += '"';
    for (char c : text) {
        if (c == '"')
            out += '"';
        out += c;
    }
    out += '"';
}

void appendField(std::string& out, const SensorData& d, SensorField f)
{
    switch (f) {
    case SensorField::Latitude: appendNumber(out, d.latitude); break;
    case SensorField::Longitude: appendNumber(out, d.longitude); break;
    case SensorField::Satellites:
        if (d.satellites >= 0)
            appendNumber(out, d.satellites);   // negativo = sin dato: vacío
        break;
    default: appendNumber(out, static_cast<float>(d.stored(f))); break;
    }
}

void appendMask(std::string& out, uint32_t mask)
{
    bool first = true;
    for (int i = 0; i < static_cast<int>(SensorField::Count); ++i) {
        if (mask & (1u << i)) {
            if (!first)
                out += '|';
            out += SensorData::fieldName(static_cast<SensorField>(i));
            first = false;
        }
    }
}

// Columna quality (Etapa 3, DAT-15): «campo:motivo» separados por «|», en el
// orden de los campos. «suspect» sin más detalle = archivo anterior a la Etapa 3.
struct Reason {
    const char* name;
    uint32_t SensorData::*mask;
};
const Reason kReasons[] = {
    {"out_of_range", &SensorData::invalidMask},
    {"rate_exceeded", &SensorData::rateMask},
    {"spike", &SensorData::spikeMask},
    {"no_fix", &SensorData::noFixMask},
};

void appendQuality(std::string& out, const SensorData& d)
{
    bool first = true;
    const auto add = [&](int field, const char* reason) {
        if (!first)
            out += '|';
        out += SensorData::fieldName(static_cast<SensorField>(field));
        out += ':';
        out += reason;
        first = false;
    };
    const uint32_t detailed = d.rateMask | d.spikeMask | d.noFixMask;
    for (int i = 0; i < static_cast<int>(SensorField::Count); ++i) {
        const uint32_t bit = 1u << i;
        for (const Reason& r : kReasons) {
            if (d.*(r.mask) & bit)
                add(i, r.name);
        }
        if ((d.suspectMask & bit) && !(detailed & bit))
            add(i, "suspect");
    }
}

SensorField fieldNamed(const QString& name)
{
    for (int i = 0; i < static_cast<int>(SensorField::Count); ++i) {
        if (name == QLatin1String(SensorData::fieldName(static_cast<SensorField>(i))))
            return static_cast<SensorField>(i);
    }
    return SensorField::Count;
}

// Un motivo desconocido (de una versión posterior) se conserva como dudoso.
void parseQuality(const QString& text, SensorData& s)
{
    for (const QString& entry : text.split('|', Qt::SkipEmptyParts)) {
        const int colon = int(entry.indexOf(':'));
        const SensorField f = colon > 0 ? fieldNamed(entry.left(colon).trimmed()) : SensorField::Count;
        if (f == SensorField::Count)
            continue;
        const QString reason = entry.mid(colon + 1).trimmed();
        bool known = false;
        for (const Reason& r : kReasons) {
            if (reason == QLatin1String(r.name)) {
                s.*(r.mask) |= fieldBit(f);
                known = true;
            }
        }
        if (!known)
            s.suspectMask |= fieldBit(f);
    }
    s.suspectMask |= s.rateMask | s.spikeMask | s.noFixMask;
}

uint32_t parseMask(const QString& text)
{
    uint32_t mask = 0;
    for (const QString& name : text.split('|', Qt::SkipEmptyParts)) {
        for (int i = 0; i < static_cast<int>(SensorField::Count); ++i) {
            if (name.trimmed() == QLatin1String(SensorData::fieldName(static_cast<SensorField>(i))))
                mask |= 1u << i;
        }
    }
    return mask;
}

// CSV con comillas (RFC 4180 simplificado: una fila por línea).
QStringList splitCsv(const QString& line)
{
    QStringList out;
    QString cur;
    bool quoted = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line[i];
        if (quoted) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    cur += '"';
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                cur += c;
            }
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',') {
            out << cur;
            cur.clear();
        } else {
            cur += c;
        }
    }
    out << cur;
    return out;
}

// Número de una celda: vacía -> NaN (sin dato); ilegible -> false.
bool cellNumber(const QString& cell, double& out)
{
    const QString t = cell.trimmed();
    if (t.isEmpty()) {
        out = SensorData::kNaN;
        return true;
    }
    bool ok = false;
    out = t.toDouble(&ok);
    return ok && std::isfinite(out);
}

void setNumeric(SensorData& s, SensorField f, double v)
{
    switch (f) {
    case SensorField::Latitude: s.latitude = v; break;
    case SensorField::Longitude: s.longitude = v; break;
    case SensorField::Secs: s.secs = float(v); break;
    case SensorField::Satellites: s.satellites = std::isfinite(v) ? int(v) : -1; break;
    case SensorField::Hdop: s.hdop = float(v); break;
    case SensorField::Roll: s.Roll = float(v); break;
    case SensorField::Pitch: s.Pitch = float(v); break;
    case SensorField::Yaw: s.Yaw = float(v); break;
    case SensorField::Servo1: s.Servo1 = float(v); break;
    case SensorField::Servo2: s.Servo2 = float(v); break;
    case SensorField::Servo3: s.Servo3 = float(v); break;
    case SensorField::Servo4: s.Servo4 = float(v); break;
    case SensorField::AltDiff: s.AltDiff = float(v); break;
    case SensorField::Pressure: s.pressure = float(v); break;
    case SensorField::Temperature: s.temperature = float(v); break;
    default: break;
    }
}

// Columnas de los formatos anteriores, en orden, a partir de `first`.
bool readLegacyRow(const QStringList& v, int first, SensorData& s)
{
    if (v.size() < first + 17)
        return false;
    static const SensorField order[] = {
        SensorField::Latitude, SensorField::Longitude, SensorField::Date, SensorField::UtcTime,
        SensorField::Secs, SensorField::Satellites, SensorField::Hdop, SensorField::Roll,
        SensorField::Pitch, SensorField::Yaw, SensorField::Servo1, SensorField::Servo2,
        SensorField::Servo3, SensorField::Servo4, SensorField::AltDiff, SensorField::Pressure,
        SensorField::Temperature};
    for (int i = 0; i < 17; ++i) {
        const SensorField f = order[i];
        const QString cell = v[first + i];
        if (f == SensorField::Date) {
            s.date = cell.trimmed().toStdString();
        } else if (f == SensorField::UtcTime) {
            s.utc_time = cell.trimmed().toStdString();
        } else {
            double x = 0;
            if (!cellNumber(cell, x))
                x = SensorData::kNaN;
            setNumeric(s, f, x);
        }
    }
    return true;
}

bool readV1Row(const QStringList& v, const QHash<QString, int>& col, SensorData& s)
{
    const auto cell = [&](const char* name) -> QString {
        const int i = col.value(QLatin1String(name), -1);
        return (i >= 0 && i < v.size()) ? v[i] : QString();
    };
    if (v.size() < col.size())
        return false;
    s.seq = cell("seq").toULongLong();
    const QDateTime t = QDateTime::fromString(cell("t_rx_utc"), Qt::ISODateWithMs);
    s.rxUtcMs = t.isValid() ? t.toMSecsSinceEpoch() : 0;
    s.rxMonoNs = cell("t_rx_mono_ns").toLongLong();
    s.date = cell("gps_date").toStdString();
    s.utc_time = cell("gps_time").toStdString();
    for (SensorField f : kNumericOrder) {
        double x = 0;
        if (!cellNumber(cell(SensorData::fieldName(f)), x))
            return false;
        setNumeric(s, f, x);
    }
    s.invalidMask |= parseMask(cell("invalid"));
    s.suspectMask = parseMask(cell("suspect"));
    parseQuality(cell("quality"), s);   // vacía en archivos anteriores a la Etapa 3
    double x = 0;
    if (cellNumber(cell("batt_v"), x)) s.link.batteryV = float(x);
    if (cellNumber(cell("rssi_dbm"), x)) s.link.rssiDbm = float(x);
    bool ok = false;
    if (const int deploy = cell("deploy").toInt(&ok); ok) s.link.deploy = deploy;
    if (const qlonglong packet = cell("packet").toLongLong(&ok); ok) s.link.packet = packet;
    return true;
}

} // namespace

std::string formatSample(const SensorData& d, bool withLink)
{
    std::string out;
    out.reserve(256);
    appendNumber(out, d.seq);
    out += ',';
    // Sin hora de recepción (sesiones convertidas de formatos anteriores): vacíos,
    // nunca 1970-01-01.
    if (d.rxUtcMs != 0)
        out += isoUtc(d.rxUtcMs);
    out += ',';
    if (d.rxUtcMs != 0)
        appendNumber(out, d.rxMonoNs);
    out += ',';
    appendText(out, d.date);
    out += ',';
    appendText(out, d.utc_time);
    for (SensorField f : kNumericOrder) {
        out += ',';
        appendField(out, d, f);
    }
    out += ',';
    appendMask(out, d.invalidMask);
    out += ',';
    appendMask(out, d.suspectMask);
    out += ',';
    appendQuality(out, d);
    if (withLink) {
        out += ',';
        appendNumber(out, d.link.batteryV);
        out += ',';
        appendNumber(out, d.link.rssiDbm);
        out += ',';
        if (d.link.deploy >= 0)
            appendNumber(out, d.link.deploy);
        out += ',';
        if (d.link.packet >= 0)
            appendNumber(out, d.link.packet);
    }
    out += '\n';
    return out;
}

std::string formatRaw(uint64_t seq, int64_t rxUtcMs, int64_t rxMonoNs, const char* status,
                      const QByteArray& line)
{
    std::string out;
    out.reserve(64 + size_t(line.size()));
    appendNumber(out, seq);
    out += '\t';
    out += isoUtc(rxUtcMs);
    out += '\t';
    appendNumber(out, rxMonoNs);
    out += '\t';
    out += status;
    out += '\t';
    out += escapeRaw(line);
    out += '\n';
    return out;
}

std::string formatError(const SensorData& d, const std::string& detail)
{
    std::string out;
    appendNumber(out, d.latitude);
    out += ',';
    appendNumber(out, d.longitude);
    out += ',';
    appendText(out, d.date);
    out += ',';
    appendText(out, d.utc_time);
    out += ',';
    appendNumber(out, d.satellites);
    out += ',';
    appendNumber(out, d.hdop);
    out += ',';
    out += detail;
    out += '\n';
    return out;
}

std::string escapeRaw(const QByteArray& bytes)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(size_t(bytes.size()));
    for (char ch : bytes) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '\t': out += "\\t"; break;
        case '\r': out += "\\r"; break;
        case '\n': out += "\\n"; break;
        default:
            if (c < 0x20 || c >= 0x7F) {
                out += "\\x";
                out += hex[c >> 4];
                out += hex[c & 0x0F];
            } else {
                out += char(c);
            }
        }
    }
    return out;
}

QByteArray unescapeRaw(const std::string& text)
{
    const auto hexValue = [](char h) -> int {
        if (h >= '0' && h <= '9') return h - '0';
        if (h >= 'A' && h <= 'F') return h - 'A' + 10;
        if (h >= 'a' && h <= 'f') return h - 'a' + 10;
        return -1;
    };
    QByteArray out;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c != '\\' || i + 1 >= text.size()) {
            out += c;
            continue;
        }
        const char n = text[++i];
        switch (n) {
        case '\\': out += '\\'; break;
        case 't': out += '\t'; break;
        case 'r': out += '\r'; break;
        case 'n': out += '\n'; break;
        case 'x': {
            const int hi = i + 1 < text.size() ? hexValue(text[i + 1]) : -1;
            const int lo = i + 2 < text.size() ? hexValue(text[i + 2]) : -1;
            if (hi >= 0 && lo >= 0) {
                out += char(hi * 16 + lo);
                i += 2;
            } else {
                out += "\\x";
            }
            break;
        }
        default:
            out += '\\';
            out += n;
        }
    }
    return out;
}

// Fecha civil (proleptic gregoriana) a partir de días desde 1970-01-01
// (algoritmo civil_from_days de H. Hinnant). Evita QDateTime en cada muestra.
static void civilFromDays(int64_t z, int64_t& y, unsigned& m, unsigned& d)
{
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = unsigned(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y = int64_t(yoe) + era * 400 + (m <= 2 ? 1 : 0);
}

std::string isoUtc(int64_t msSinceEpoch)
{
    const auto floorDiv = [](int64_t a, int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0))); };
    const int64_t secs = floorDiv(msSinceEpoch, 1000);
    const int ms = int(msSinceEpoch - secs * 1000);
    const int64_t days = floorDiv(secs, 86400);
    const int sod = int(secs - days * 86400);
    int64_t y = 0;
    unsigned mo = 0, d = 0;
    civilFromDays(days, y, mo, d);
    char buf[96];   // holgado para cualquier int: gcc no conoce los rangos (-Wformat-truncation)
    std::snprintf(buf, sizeof(buf), "%04d-%02u-%02uT%02d:%02d:%02d.%03dZ", int(y), mo, d,
                  sod / 3600, (sod / 60) % 60, sod % 60, ms);
    return buf;
}

std::string formatLegacy17(const SensorData& d, bool keepInvalid)
{
    static const SensorField order[] = {
        SensorField::Latitude, SensorField::Longitude, SensorField::Date, SensorField::UtcTime,
        SensorField::Secs, SensorField::Satellites, SensorField::Hdop, SensorField::Roll,
        SensorField::Pitch, SensorField::Yaw, SensorField::Servo1, SensorField::Servo2,
        SensorField::Servo3, SensorField::Servo4, SensorField::AltDiff, SensorField::Pressure,
        SensorField::Temperature};
    std::string out;
    out.reserve(200);
    bool first = true;
    for (SensorField f : order) {
        if (!first)
            out += ',';
        first = false;
        if (f == SensorField::Date) {
            appendText(out, d.date);
            continue;
        }
        if (f == SensorField::UtcTime) {
            appendText(out, d.utc_time);
            continue;
        }
        const double v = keepInvalid ? d.stored(f) : d.numeric(f);
        if (!std::isfinite(v))
            continue;   // vacío = sin dato (o inválido)
        if (f == SensorField::Latitude || f == SensorField::Longitude)
            appendNumber(out, v);
        else if (f == SensorField::Satellites)
            appendNumber(out, int(v));
        else
            appendNumber(out, static_cast<float>(v));
    }
    out += '\n';
    return out;
}

const char* formatId(Format format)
{
    switch (format) {
    case Format::SamplesV1: return "samples-v1";
    case Format::LegacyCleanSession: return "legacy-clean-session";
    case Format::Legacy17: return "legacy-17";
    case Format::Unknown: break;
    }
    return "unknown";
}

const char* formatName(Format format)
{
    switch (format) {
    case Format::SamplesV1: return "samples-v1";
    case Format::LegacyCleanSession: return "clean_session (anterior a la Etapa 1)";
    case Format::Legacy17: return "CSV de 17 columnas (anterior a la Etapa 1)";
    case Format::Unknown: break;
    }
    return "desconocido";
}

struct Reader::State {
    QFile file;
    QHash<QString, int> v1Columns;
    QString pending;        // primera fila de un archivo sin encabezado
    bool hasPending = false;
    bool discardingLine = false;
};

Reader::Reader() : m(new State) {}

Reader::~Reader()
{
    delete m;
}

Reader::ReadStatus Reader::nextLine(QString& line, int& chunksLeft)
{
    while (chunksLeft > 0) {
        --chunksLeft;
        const QByteArray bytes = m->file.readLine(kMaxLineBytes + 2);
        if (bytes.isEmpty()) {
            if (m->file.error() != QFileDevice::NoError)
                m_error = QStringLiteral("No se pudo leer %1: %2").arg(m->file.fileName(), m->file.errorString());
            return ReadStatus::End;
        }
        const bool ended = bytes.endsWith('\n') || m->file.atEnd();
        if (m->discardingLine || bytes.size() > kMaxLineBytes) {
            if (!m->discardingLine)
                ++m_skipped;
            m->discardingLine = !ended;
            continue;
        }
        line = QString::fromUtf8(bytes);
        if (line.endsWith(QLatin1Char('\n')))
            line.chop(1);
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
        if (!line.trimmed().isEmpty())
            return ReadStatus::Row;
    }
    return ReadStatus::Yield;
}

bool Reader::open(const QString& path)
{
    m->file.close();
    m->hasPending = false;
    m->discardingLine = false;
    m->v1Columns.clear();
    m_format = Format::Unknown;
    m_error.clear();
    m_skipped = 0;
    m->file.setFileName(path);
    if (!m->file.open(QIODevice::ReadOnly)) {
        m_error = QStringLiteral("No se pudo abrir %1: %2").arg(path, m->file.errorString());
        return false;
    }
    QString header;
    int probeChunks = 64;
    ReadStatus status = nextLine(header, probeChunks);
    // Grabaciones anteriores: primera línea "Tiempo de grabación: hh:mm:ss".
    if (status == ReadStatus::Row && header.startsWith(QStringLiteral("Tiempo de grabaci")))
        status = nextLine(header, probeChunks);
    if (status != ReadStatus::Row) {
        if (m_error.isEmpty())
            m_error = status == ReadStatus::Yield ? QStringLiteral("No se encontró el encabezado CSV al inicio del archivo")
                                                 : QStringLiteral("El archivo no contiene datos");
        return false;
    }
    if (header.startsWith(QChar(0xFEFF)))
        header.remove(0, 1);   // BOM de UTF-8 (archivos guardados con Excel)

    if (header.startsWith(QStringLiteral("seq,t_rx_utc,"))) {
        m_format = Format::SamplesV1;
        const QStringList names = splitCsv(header);
        for (int c = 0; c < names.size(); ++c)
            m->v1Columns.insert(names[c].trimmed(), c);
    } else if (header.startsWith(QStringLiteral("Hora,Latitud,Longitud,"))) {
        m_format = Format::LegacyCleanSession;
    } else if (header.startsWith(QStringLiteral("Latitud,Longitud,Fecha,"))) {
        m_format = Format::Legacy17;
    } else {
        // processed_telemetry.csv: sin encabezado, 17 columnas numéricas.
        const QStringList v = splitCsv(header);
        double x = 0;
        if (v.size() == 17 && cellNumber(v[0], x) && std::isfinite(x)) {
            m_format = Format::Legacy17;
            m->pending = header;
            m->hasPending = true;
        }
    }
    if (m_format == Format::Unknown) {
        m_error = QStringLiteral("Formato no reconocido: se esperaba un CSV de sesión de BUHO_CURRU");
        return false;
    }
    return true;
}

bool Reader::next(SensorData& s)
{
    auto status = ReadStatus::Yield;
    while (status == ReadStatus::Yield) {
        int chunks = 64;
        status = nextWithin(s, chunks);
    }
    return status == ReadStatus::Row;
}

Reader::ReadStatus Reader::nextWithin(SensorData& s, int& chunksLeft)
{
    QString line;
    for (;;) {
        if (m->hasPending) {
            line = m->pending;
            m->hasPending = false;
        } else {
            const ReadStatus status = nextLine(line, chunksLeft);
            if (status != ReadStatus::Row)
                return status;
        }
        const QStringList v = splitCsv(line);
        SensorData row;
        bool ok = false;
        switch (m_format) {
        case Format::SamplesV1: ok = readV1Row(v, m->v1Columns, row); break;
        case Format::LegacyCleanSession: ok = readLegacyRow(v, 1, row); break;
        case Format::Legacy17: ok = readLegacyRow(v, 0, row); break;
        case Format::Unknown: break;
        }
        if (ok) {
            s = row;
            return ReadStatus::Row;
        }
        ++m_skipped;
    }
}

qint64 Reader::bytesRead() const
{
    return m->file.isOpen() ? m->file.pos() : 0;
}

qint64 Reader::totalBytes() const
{
    return m->file.size();
}

ReadResult readFile(const QString& path)
{
    ReadResult result;
    Reader reader;
    const bool opened = reader.open(path);
    result.format = reader.format();
    if (!opened) {
        result.error = reader.error();
        return result;
    }
    SensorData s;
    while (reader.next(s))
        result.rows.push_back(s);
    result.skippedLines = reader.skippedLines();
    result.error = reader.error();
    if (result.error.isEmpty() && result.rows.empty())
        result.error = QStringLiteral("El archivo no contiene filas de datos legibles");
    return result;
}

} // namespace TelemetryCsv
