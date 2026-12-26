#include "infrastructure/storage/SessionTools.h"

#include "core/quality/DataCleaner.h"
#include "core/quality/SamplePipeline.h"
#include "core/telemetry/TelemetryParser.h"
#include "infrastructure/storage/SessionWriter.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QTimeZone>

namespace SessionTools {

namespace {

QDateTime parseUtc(const QString& text)
{
    QDateTime t = QDateTime::fromString(text, Qt::ISODateWithMs);
    return t.isValid() ? t.toUTC() : QDateTime();
}

// Hora UTC a partir de la fecha y hora del GPS ("2025-06-24", "12:34:56[.zzz]").
QDateTime gpsUtc(const SensorData& s)
{
    const QString text = QString::fromStdString(s.date + "T" + s.utc_time).trimmed();
    for (const char* format : {"yyyy-MM-ddTHH:mm:ss.zzz", "yyyy-MM-ddTHH:mm:ss"}) {
        QDateTime t = QDateTime::fromString(text, QLatin1String(format));
        if (t.isValid()) {
            t.setTimeZone(QTimeZone::UTC);
            return t;
        }
    }
    return QDateTime();
}

bool emptyOrMissing(const QString& path)
{
    const QFileInfo info(path);
    return !info.exists() || (info.isDir() && QDir(path).isEmpty());
}

} // namespace

// ---- raw.log ------------------------------------------------------------------

RawLogReader::RawLogReader() : m_file(new QFile) {}

RawLogReader::~RawLogReader()
{
    delete m_file;
}

bool RawLogReader::open(const QString& path, QString* error)
{
    m_file->setFileName(path);
    if (!m_file->open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("No se pudo abrir %1: %2").arg(path, m_file->errorString());
        return false;
    }
    QByteArray header = m_file->readLine();
    while (header.endsWith('\n') || header.endsWith('\r'))
        header.chop(1);
    if (header != TelemetryCsv::kRawLogHeader) {
        if (error)
            *error = QStringLiteral("%1 no es un raw.log de BUHO_CURRU (encabezado inesperado)").arg(path);
        return false;
    }
    return true;
}

bool RawLogReader::next(RawLine& line)
{
    while (!m_file->atEnd()) {
        QByteArray text = m_file->readLine();
        while (text.endsWith('\n') || text.endsWith('\r'))
            text.chop(1);
        if (text.isEmpty())
            continue;
        const QList<QByteArray> cols = text.split('\t');
        bool okSeq = false, okMono = false;
        RawLine row;
        if (cols.size() == 5) {
            row.seq = cols[0].toULongLong(&okSeq);
            row.rxMonoNs = cols[2].toLongLong(&okMono);
            const QDateTime t = parseUtc(QString::fromLatin1(cols[1]));
            row.rxUtcMs = t.isValid() ? t.toMSecsSinceEpoch() : 0;
            row.status = QString::fromLatin1(cols[3]);
            row.payload = TelemetryCsv::unescapeRaw(cols[4].toStdString());
            if (okSeq && okMono && t.isValid() && !row.status.isEmpty()) {
                line = row;
                return true;
            }
        }
        ++m_malformed;
    }
    return false;
}

// ---- utilidades ---------------------------------------------------------------

QString recoveredDir(const QString& sessionDir)
{
    return QDir::cleanPath(sessionDir) + QStringLiteral("_recuperada");
}

QStringList unclosedSessions(const QString& sessionsDir, const QString& exclude)
{
    QStringList out;
    const QString skip = exclude.isEmpty() ? QString() : QDir::cleanPath(QFileInfo(exclude).absoluteFilePath());
    const QFileInfoList dirs = QDir(sessionsDir).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo& d : dirs) {
        const QString dir = QDir::cleanPath(d.absoluteFilePath());
        if (dir == skip)
            continue;
        const QJsonObject m = readManifest(dir);
        if (m.value(QStringLiteral("state")).toString() != QLatin1String("open"))
            continue;
        if (readManifest(recoveredDir(dir)).value(QStringLiteral("state")).toString() == QLatin1String("closed"))
            continue;   // ya tiene su copia recuperada
        out << dir;
    }
    return out;
}

Result recover(const QString& sessionDir)
{
    QStringList warnings;
    const QualityRules rules = manifestRules(readManifest(sessionDir), &warnings);
    Result r = reprocess(sessionDir, rules, recoveredDir(sessionDir));
    r.warnings = warnings + r.warnings;
    return r;
}

QString fileSha256(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(&f);
    return QString::fromLatin1(hash.result().toHex());
}

QJsonObject readManifest(const QString& sessionDir)
{
    QFile f(QDir(sessionDir).filePath(QStringLiteral("manifest.json")));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

QualityRules manifestRules(const QJsonObject& manifest, QStringList* warnings)
{
    const QJsonObject rules = manifest.value(QStringLiteral("quality")).toObject().value(QStringLiteral("rules")).toObject();
    if (rules.isEmpty()) {
        if (warnings)
            warnings->append(QStringLiteral("La sesión no guarda sus reglas de calidad (anterior a la Etapa 3): "
                                            "se usan las de config/defaults.json"));
        return QualityRules();
    }
    QStringList problems;
    const QualityRules parsed = QualityRules::fromJson(rules, &problems);
    if (!problems.isEmpty() && warnings) {
        warnings->append(QStringLiteral("Las reglas del manifiesto no se pueden usar (%1): se usan las de "
                                        "config/defaults.json").arg(problems.join(QStringLiteral("; "))));
    }
    const int algorithm = manifest.value(QStringLiteral("quality")).toObject().value(QStringLiteral("algorithm")).toInt();
    if (problems.isEmpty() && algorithm != QualityRules::kAlgorithmVersion && warnings) {
        warnings->append(QStringLiteral("La sesión se validó con la versión %1 del algoritmo de calidad y esta "
                                        "aplicación usa la %2: las marcas pueden cambiar")
                             .arg(algorithm).arg(QualityRules::kAlgorithmVersion));
    }
    return parsed;
}

// ---- reproceso ----------------------------------------------------------------

Result reprocess(const QString& sessionDir, const QualityRules& rules, const QString& outDir)
{
    Result r;
    const QString rawPath = QDir(sessionDir).filePath(QStringLiteral("raw.log"));
    RawLogReader reader;
    if (!reader.open(rawPath, &r.error))
        return r;
    if (!emptyOrMissing(outDir)) {
        r.error = QStringLiteral("%1 ya existe y no está vacía: no se sobrescribe").arg(outDir);
        return r;
    }

    const QJsonObject original = readManifest(sessionDir);
    SessionWriter::Manifest m;
    m.kind = QStringLiteral("reprocessed");
    m.rules = rules;
    m.withEvents = false;
    m.operatorName = original.value(QStringLiteral("operator")).toString();
    const QJsonValue originalId = original.value(QStringLiteral("session_id"));
    m.source = QJsonObject{
        {QStringLiteral("kind"), QStringLiteral("session")},
        {QStringLiteral("directory"), QFileInfo(sessionDir).fileName()},
        {QStringLiteral("session_id"), originalId.isString() ? originalId : QJsonValue(QJsonValue::Null)},
        {QStringLiteral("raw_sha256"), fileSha256(rawPath)},
        // Sin manifiesto original (Etapas 1 y 2): null, no una clave ausente.
        {QStringLiteral("serial"), original.contains(QStringLiteral("source")) ? original.value(QStringLiteral("source"))
                                                                               : QJsonValue(QJsonValue::Null)},
    };

    DataCleaner cleaner(rules);
    bool crcExpected = false;
    SessionWriter writer;
    QDateTime start = parseUtc(original.value(QStringLiteral("started_utc")).toString());
    RawLine line;
    while (reader.next(line)) {
        if (!writer.isOpen()) {
            if (!start.isValid())
                start = QDateTime::fromMSecsSinceEpoch(line.rxUtcMs, QTimeZone::UTC);
            if (!writer.openSessionAt(outDir, start, m, &r.error))
                return r;
        }
        ++r.rawLines;
        const QByteArray status = line.status.toLatin1();
        if (line.status == QLatin1String("ignored") || line.status == QLatin1String("overlong")
            || line.status == QLatin1String("reply") || line.status == QLatin1String("partial")) {
            // En vivo no se procesaron: recepción desactivada, línea truncada o
            // empezada, o respuesta de la aviónica a una orden.
            writer.writeRaw(line.seq, line.rxUtcMs, line.rxMonoNs, status.constData(), line.payload);
            continue;
        }
        SensorData s;
        s.seq = line.seq;
        s.rxUtcMs = line.rxUtcMs;
        s.rxMonoNs = line.rxMonoNs;
        const PipelineResult p = validateLine(line.payload, s, cleaner, &crcExpected);
        writer.writeRaw(line.seq, line.rxUtcMs, line.rxMonoNs, parseStatusName(p.status), line.payload);
        if (p.accepted()) {
            writer.writeSample(s);
            ++r.samples;
        }
    }
    r.skipped = reader.malformed();
    if (!writer.isOpen()) {
        r.error = QStringLiteral("%1 no contiene líneas").arg(rawPath);
        return r;
    }
    if (r.skipped > 0)
        r.warnings << QStringLiteral("%1 filas mal formadas de raw.log omitidas").arg(r.skipped);
    r.sessionId = writer.sessionId();
    r.output = writer.directory();
    const QDateTime end = parseUtc(original.value(QStringLiteral("ended_utc")).toString());
    writer.close(end);
    r.ok = true;
    return r;
}

// ---- conversión ---------------------------------------------------------------

Result convertLegacy(const QString& csvPath, const QualityRules& rules, const QString& outDir)
{
    Result r;
    TelemetryCsv::Reader reader;
    if (!reader.open(csvPath)) {
        r.error = reader.error();
        return r;
    }
    if (!emptyOrMissing(outDir)) {
        r.error = QStringLiteral("%1 ya existe y no está vacía: no se sobrescribe").arg(outDir);
        return r;
    }

    const TelemetryCsv::Format format = reader.format();
    QJsonArray notes;
    if (format != TelemetryCsv::Format::SamplesV1) {
        notes << QStringLiteral("Formato anterior a la Etapa 1: según el archivo, los valores pueden haber pasado "
                                "por la limpieza de entonces, que sustituía valores (DAT-01/04/05/06).");
        notes << QStringLiteral("Sin hora de recepción: t_rx_utc y t_rx_mono_ns vacíos; la tasa no se evalúa.");
    }
    if (format == TelemetryCsv::Format::LegacyCleanSession)
        notes << QStringLiteral("Latitud y longitud con 3 decimales (unos 111 m de resolución, DAT-02).");

    SessionWriter::Manifest m;
    m.kind = QStringLiteral("converted");
    m.rules = rules;
    m.withRawLog = false;
    m.withEvents = false;

    DataCleaner cleaner(rules);
    SessionWriter writer;
    SensorData s;
    uint64_t index = 0;
    while (reader.next(s)) {
        ++index;
        if (!writer.isOpen()) {
            QString basis = QStringLiteral("t_rx_utc");
            QDateTime start = s.rxUtcMs != 0 ? QDateTime::fromMSecsSinceEpoch(s.rxUtcMs, QTimeZone::UTC) : QDateTime();
            if (!start.isValid()) {
                start = gpsUtc(s);
                basis = QStringLiteral("gps");
            }
            if (!start.isValid()) {
                start = QFileInfo(csvPath).lastModified().toUTC();
                basis = QStringLiteral("file_mtime");
            }
            m.source = QJsonObject{
                {QStringLiteral("kind"), QStringLiteral("csv")},
                {QStringLiteral("file"), QFileInfo(csvPath).fileName()},
                {QStringLiteral("format"), QLatin1String(TelemetryCsv::formatId(format))},
                {QStringLiteral("sha256"), fileSha256(csvPath)},
                {QStringLiteral("started_from"), basis},
                {QStringLiteral("notes"), notes},
            };
            if (!writer.openSessionAt(outDir, start, m, &r.error))
                return r;
        }
        if (s.seq == 0)
            s.seq = index;
        s.replayed = false;
        cleaner.assess(s);   // marcas recalculadas; ningún valor cambia
        writer.writeSample(s);
        ++r.samples;
    }
    r.skipped = reader.skippedLines();
    if (!reader.error().isEmpty()) {
        r.error = reader.error();
        if (writer.isOpen()) {
            r.output = writer.directory();
            r.warnings << QStringLiteral("Conversión incompleta: %1 filas guardadas en %2").arg(r.samples).arg(r.output);
            writer.close();
        }
        return r;
    }
    if (!writer.isOpen()) {
        r.error = QStringLiteral("El archivo no contiene filas de datos legibles");
        return r;
    }
    if (r.skipped > 0)
        r.warnings << QStringLiteral("%1 filas ilegibles omitidas").arg(r.skipped);
    r.sessionId = writer.sessionId();
    r.output = writer.directory();
    writer.close();
    r.ok = true;
    return r;
}

// ---- exportación --------------------------------------------------------------

Result exportLegacy17(const QString& input, const QString& outFile, bool keepInvalid)
{
    Result r;
    const QString path = QFileInfo(input).isDir() ? QDir(input).filePath(QStringLiteral("samples.csv")) : input;
    TelemetryCsv::Reader reader;
    if (!reader.open(path)) {
        r.error = reader.error();
        return r;
    }
    if (QFileInfo::exists(outFile)) {
        r.error = QStringLiteral("%1 ya existe: no se sobrescribe").arg(outFile);
        return r;
    }
    QDir().mkpath(QFileInfo(outFile).absolutePath());
    QSaveFile out(outFile);
    if (!out.open(QIODevice::WriteOnly)) {
        r.error = QStringLiteral("No se pudo crear %1: %2").arg(outFile, out.errorString());
        return r;
    }
    out.write(TelemetryCsv::kLegacy17Header);
    out.write("\n");
    SensorData s;
    while (reader.next(s)) {
        const std::string row = TelemetryCsv::formatLegacy17(s, keepInvalid);
        out.write(row.data(), qint64(row.size()));
        ++r.samples;
    }
    r.skipped = reader.skippedLines();
    if (r.samples == 0 || !reader.error().isEmpty()) {
        out.cancelWriting();
        r.error = reader.error().isEmpty() ? QStringLiteral("El archivo no contiene filas de datos legibles")
                                           : reader.error();
        return r;
    }
    if (!out.commit()) {
        r.error = QStringLiteral("No se pudo escribir %1: %2").arg(outFile, out.errorString());
        return r;
    }
    if (r.skipped > 0)
        r.warnings << QStringLiteral("%1 filas ilegibles omitidas").arg(r.skipped);
    r.output = outFile;
    r.ok = true;
    return r;
}

} // namespace SessionTools
