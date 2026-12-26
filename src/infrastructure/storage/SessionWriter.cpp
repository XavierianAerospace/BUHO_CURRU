#include "infrastructure/storage/SessionWriter.h"

#include "infrastructure/storage/DataPaths.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>

#include <filesystem>

#ifndef BUHO_GIT_COMMIT
#define BUHO_GIT_COMMIT ""
#endif

namespace {

constexpr size_t kBufferBytes = 64 * 1024;

QString timestampName(const QDateTime& startUtc)
{
    return startUtc.toUTC().toString(QStringLiteral("yyyy-MM-dd'T'HHmmss'Z'"));
}

// Primer nombre libre: base, base_2, base_3...
QString uniquePath(const QString& base, const QString& suffix)
{
    QString candidate = base + suffix;
    for (int n = 2; QFileInfo::exists(candidate); ++n)
        candidate = QStringLiteral("%1_%2%3").arg(base).arg(n).arg(suffix);
    return candidate;
}

QString iso(const QDateTime& utc)
{
    return QString::fromStdString(TelemetryCsv::isoUtc(utc.toMSecsSinceEpoch()));
}

QJsonObject fileEntry(const char* name, const char* format)
{
    return QJsonObject{{QStringLiteral("name"), QLatin1String(name)},
                       {QStringLiteral("format"), QLatin1String(format)},
                       {QStringLiteral("version"), 1}};
}

} // namespace

SessionWriter::~SessionWriter()
{
    close();
}

QJsonObject SessionWriter::appInfo()
{
    const QString commit = QStringLiteral(BUHO_GIT_COMMIT);
    return QJsonObject{{QStringLiteral("name"), QStringLiteral("BUHO_CURRU")},
                       {QStringLiteral("commit"), commit.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(commit)}};
}

bool SessionWriter::openStream(std::ofstream& stream, std::vector<char>& buffer, const QString& path,
                               bool append, QString* error)
{
    buffer.resize(kBufferBytes);
    stream.rdbuf()->pubsetbuf(buffer.data(), std::streamsize(buffer.size()));
    std::ios::openmode mode = std::ios::out | std::ios::binary;
    if (append)
        mode |= std::ios::app;
    stream.open(std::filesystem::path(path.toStdWString()), mode);
    if (!stream.is_open() && error)
        *error = QStringLiteral("No se pudo abrir %1").arg(path);
    return stream.is_open();
}

bool SessionWriter::openSession(const QDateTime& startUtc, QString* error)
{
    return openSession(startUtc, Manifest{}, error);
}

bool SessionWriter::openSession(const QDateTime& startUtc, const Manifest& manifest, QString* error)
{
    close();
    const QString root = DataPaths::sessionsDir();
    if (!QDir().mkpath(root)) {
        if (error)
            *error = QStringLiteral("No se pudo crear %1").arg(root);
        return false;
    }
    return openFiles(uniquePath(root + "/" + timestampName(startUtc), QString()), startUtc, manifest, error);
}

bool SessionWriter::openSessionAt(const QString& directory, const QDateTime& startUtc, const Manifest& manifest,
                                  QString* error)
{
    close();
    const QDir dir(directory);
    if (dir.exists() && !dir.isEmpty()) {
        if (error)
            *error = QStringLiteral("%1 ya existe y no está vacía: no se sobrescribe una sesión").arg(directory);
        return false;
    }
    return openFiles(QDir::cleanPath(dir.absolutePath()), startUtc, manifest, error);
}

bool SessionWriter::openFiles(const QString& directory, const QDateTime& startUtc, const Manifest& manifest,
                              QString* error)
{
    dir_ = directory;
    if (!QDir().mkpath(dir_)) {
        if (error)
            *error = QStringLiteral("No se pudo crear %1").arg(dir_);
        dir_.clear();
        return false;
    }
    manifest_ = manifest;
    startUtc_ = startUtc.toUTC();
    sessionId_ = QUuid::createUuid().toString(QUuid::WithoutBraces);
    rawStatus_.clear();
    rawLines_ = linkRetryAt_ = 0;
    sampleCount_ = eventCount_ = 0;

    rawPath_ = manifest.withRawLog ? dir_ + "/raw.log" : QString();
    samplesPath_ = dir_ + "/samples.csv";
    const bool ok = (!manifest.withRawLog || openStream(raw_, rawBuf_, rawPath_, false, error))
                    && openStream(samples_, samplesBuf_, samplesPath_, false, error)
                    && (!manifest.withEvents || openStream(events_, eventsBuf_, dir_ + "/events.jsonl", false, error))
                    && writeManifest(QStringLiteral("open"), error);
    if (!ok) {
        sessionId_.clear();   // sin manifiesto de cierre para una sesión que no llegó a abrirse
        close();
        return false;
    }
    if (raw_.is_open())
        raw_ << TelemetryCsv::kRawLogHeader << '\n';
    samplesHeaderPending_ = true;
    return true;
}

bool SessionWriter::openRecording(const QDateTime& startUtc, QString* error)
{
    close();
    const QString root = DataPaths::recordingsDir();
    if (!QDir().mkpath(root)) {
        if (error)
            *error = QStringLiteral("No se pudo crear %1").arg(root);
        return false;
    }
    dir_.clear();
    rawPath_.clear();
    sessionId_.clear();
    samplesPath_ = uniquePath(root + "/rec_" + timestampName(startUtc), QStringLiteral(".csv"));
    if (!openStream(samples_, samplesBuf_, samplesPath_, false, error))
        return false;
    samplesHeaderPending_ = true;
    return true;
}

bool SessionWriter::writeManifest(const QString& state, QString* error)
{
    const bool closed = state == QLatin1String("closed");
    QJsonObject status;
    for (auto it = rawStatus_.begin(); it != rawStatus_.end(); ++it)
        status.insert(it.key(), it.value());
    QJsonObject m{
        {QStringLiteral("schema"), QStringLiteral("buho-session-manifest")},
        {QStringLiteral("schema_version"), 1},
        {QStringLiteral("session_id"), sessionId_},
        {QStringLiteral("kind"), manifest_.kind},
        {QStringLiteral("state"), state},
        {QStringLiteral("app"), appInfo()},
        {QStringLiteral("started_utc"), iso(startUtc_)},
        {QStringLiteral("ended_utc"), closed ? QJsonValue(iso(QDateTime::currentDateTimeUtc())) : QJsonValue(QJsonValue::Null)},
        {QStringLiteral("source"), manifest_.source},
        {QStringLiteral("operator"), manifest_.operatorName.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                                     : QJsonValue(manifest_.operatorName)},
        {QStringLiteral("files"), QJsonObject{
            {QStringLiteral("raw"), manifest_.withRawLog ? QJsonValue(fileEntry("raw.log", "buho-raw-log"))
                                                         : QJsonValue(QJsonValue::Null)},
            {QStringLiteral("samples"), fileEntry("samples.csv", "buho-samples")},
            {QStringLiteral("events"), manifest_.withEvents ? QJsonValue(fileEntry("events.jsonl", "buho-events"))
                                                            : QJsonValue(QJsonValue::Null)}}},
        {QStringLiteral("quality"), QJsonObject{
            {QStringLiteral("algorithm"), QualityRules::kAlgorithmVersion},
            {QStringLiteral("sha256"), manifest_.rules.sha256()},
            {QStringLiteral("rules"), manifest_.rules.toJson()}}},
        {QStringLiteral("counts"), QJsonObject{
            {QStringLiteral("raw_lines"), rawLines_},
            {QStringLiteral("raw_status"), status},
            {QStringLiteral("samples"), sampleCount_},
            {QStringLiteral("events"), eventCount_}}},
    };
    if (closed && endUtc_.isValid())
        m.insert(QStringLiteral("ended_utc"), iso(endUtc_));

    // QSaveFile: tras un corte de luz queda el manifiesto anterior completo, nunca
    // uno a medias.
    QSaveFile out(dir_ + QStringLiteral("/manifest.json"));
    if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(m).toJson(QJsonDocument::Indented)) < 0
        || !out.commit()) {
        if (error)
            *error = QStringLiteral("No se pudo escribir %1: %2").arg(out.fileName(), out.errorString());
        return false;
    }
    return true;
}

void SessionWriter::writeRaw(uint64_t seq, int64_t rxUtcMs, int64_t rxMonoNs, const char* status,
                             const QByteArray& line)
{
    if (!raw_.is_open())
        return;
    raw_ << TelemetryCsv::formatRaw(seq, rxUtcMs, rxMonoNs, status, line);
    ++rawLines_;
    ++rawStatus_[QString::fromLatin1(status)];
}

void SessionWriter::writeSamplesHeader(bool withLink)
{
    samples_ << TelemetryCsv::kSamplesHeader << (withLink ? TelemetryCsv::kLinkColumns : "") << '\n';
    withLink_ = withLink;
    samplesHeaderPending_ = false;
}

// La trama ampliada empezó después de la primera muestra (aviónica aún arrancando):
// se reescribe lo anterior con las columnas nuevas vacías. Si no se puede, el
// archivo sigue como estaba; los datos completos están en raw.log.
void SessionWriter::addLinkColumns()
{
    withLink_ = true;
    samples_.flush();
    samples_.close();
    const QString temporary = samplesPath_ + QStringLiteral(".tmp");
    bool ok = false;
    {
        QFile in(samplesPath_), out(temporary);
        if (in.open(QIODevice::ReadOnly) && out.open(QIODevice::WriteOnly)) {
            ok = true;
            for (bool header = true; ok && !in.atEnd(); header = false) {
                QByteArray line = in.readLine();
                if (line.endsWith('\n'))
                    line.chop(1);
                line += header ? TelemetryCsv::kLinkColumns : ",,,,";
                line += '\n';
                ok = out.write(line) == line.size();
            }
            ok = ok && out.flush();
        }
    }
    std::error_code error;
    if (ok)
        std::filesystem::rename(std::filesystem::path(temporary.toStdWString()), std::filesystem::path(samplesPath_.toStdWString()), error);
    if (!ok || error) {
        // Otro programa tiene el archivo abierto, o no hay disco: copiarlo entero con
        // cada muestra atascaría la adquisición. Se reintenta más tarde.
        QFile::remove(temporary);
        withLink_ = false;
        linkRetryAt_ = sampleCount_ + 1000;
    }
    samples_.clear();
    openStream(samples_, samplesBuf_, samplesPath_, /*append=*/true, nullptr);
}

void SessionWriter::writeSample(const SensorData& d)
{
    if (!samples_.is_open())
        return;
    if (samplesHeaderPending_)
        writeSamplesHeader(d.link.any());
    else if (!withLink_ && d.link.any() && sampleCount_ >= linkRetryAt_)
        addLinkColumns();
    samples_ << TelemetryCsv::formatSample(d, withLink_);
    ++sampleCount_;
}

void SessionWriter::writeEvent(int64_t utcMs, int64_t monoNs, const QString& type, const QJsonObject& data)
{
    if (!events_.is_open())
        return;
    QJsonObject e = data;
    e.insert(QStringLiteral("seq"), ++eventCount_);
    e.insert(QStringLiteral("t_utc"), QString::fromStdString(TelemetryCsv::isoUtc(utcMs)));
    e.insert(QStringLiteral("t_mono_ns"), qint64(monoNs));
    e.insert(QStringLiteral("type"), type);
    events_ << QJsonDocument(e).toJson(QJsonDocument::Compact).toStdString() << '\n';
}

void SessionWriter::writeError(const SensorData& d, const std::string& detail)
{
    if (!samples_.is_open())
        return;
    if (!errors_.is_open()) {
        const QString path = DataPaths::errorLogPath();
        QDir().mkpath(QFileInfo(path).absolutePath());
        const bool isNew = QFileInfo(path).size() == 0;
        if (!openStream(errors_, errorsBuf_, path, true, nullptr))
            return;
        if (isNew)
            errors_ << TelemetryCsv::kErrorLogHeader << '\n';
    }
    errors_ << TelemetryCsv::formatError(d, detail);
}

void SessionWriter::flush()
{
    for (std::ofstream* s : {&raw_, &samples_, &errors_, &events_}) {
        if (s->is_open())
            s->flush();
    }
}

void SessionWriter::close()
{
    close(QDateTime());
}

void SessionWriter::close(const QDateTime& endUtc)
{
    const bool wasSession = samples_.is_open() && !sessionId_.isEmpty();
    if (samples_.is_open() && samplesHeaderPending_)
        writeSamplesHeader(false);   // sin muestras: queda el encabezado de siempre
    for (std::ofstream* s : {&raw_, &samples_, &errors_, &events_}) {
        if (s->is_open()) {
            s->flush();
            s->close();
        }
        s->clear();
    }
    if (wasSession) {
        endUtc_ = endUtc.toUTC();
        writeManifest(QStringLiteral("closed"));   // con los archivos ya cerrados y completos
        endUtc_ = QDateTime();
    }
}
