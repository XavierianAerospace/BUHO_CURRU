#include "infrastructure/storage/SessionWriter.h"

#include "infrastructure/storage/DataPaths.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QDir>
#include <QFileInfo>

#include <filesystem>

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

} // namespace

SessionWriter::~SessionWriter()
{
    close();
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
    close();
    const QString root = DataPaths::sessionsDir();
    if (!QDir().mkpath(root)) {
        if (error)
            *error = QStringLiteral("No se pudo crear %1").arg(root);
        return false;
    }
    dir_ = uniquePath(root + "/" + timestampName(startUtc), QString());
    if (!QDir().mkpath(dir_)) {
        if (error)
            *error = QStringLiteral("No se pudo crear %1").arg(dir_);
        return false;
    }
    rawPath_ = dir_ + "/raw.log";
    samplesPath_ = dir_ + "/samples.csv";
    if (!openStream(raw_, rawBuf_, rawPath_, false, error)
        || !openStream(samples_, samplesBuf_, samplesPath_, false, error)) {
        close();
        return false;
    }
    raw_ << TelemetryCsv::kRawLogHeader << '\n';
    samples_ << TelemetryCsv::kSamplesHeader << '\n';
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
    samplesPath_ = uniquePath(root + "/rec_" + timestampName(startUtc), QStringLiteral(".csv"));
    if (!openStream(samples_, samplesBuf_, samplesPath_, false, error))
        return false;
    samples_ << TelemetryCsv::kSamplesHeader << '\n';
    return true;
}

void SessionWriter::writeRaw(uint64_t seq, int64_t rxUtcMs, int64_t rxMonoNs, const char* status,
                             const QByteArray& line)
{
    if (raw_.is_open())
        raw_ << TelemetryCsv::formatRaw(seq, rxUtcMs, rxMonoNs, status, line);
}

void SessionWriter::writeSample(const SensorData& d)
{
    if (samples_.is_open())
        samples_ << TelemetryCsv::formatSample(d);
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
    for (std::ofstream* s : {&raw_, &samples_, &errors_}) {
        if (s->is_open())
            s->flush();
    }
}

void SessionWriter::close()
{
    for (std::ofstream* s : {&raw_, &samples_, &errors_}) {
        if (s->is_open()) {
            s->flush();
            s->close();
        }
        s->clear();
    }
}
