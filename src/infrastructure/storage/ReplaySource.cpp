#include "infrastructure/storage/ReplaySource.h"

#include <QTimer>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr int kReadChunksPerTick = 64;
constexpr qint64 kMaxClock = std::numeric_limits<qint64>::max();
}

ReplaySource::ReplaySource(QObject* parent) : QObject(parent), m_timer(new QTimer(this))
{
    m_timer->setInterval(kTickMs);
    m_timer->setTimerType(Qt::PreciseTimer);
    connect(m_timer, &QTimer::timeout, this, &ReplaySource::tick);
}

ReplaySource::~ReplaySource() = default;

bool ReplaySource::open(const QString& path, QString* error)
{
    stop();
    m_reader = std::make_unique<TelemetryCsv::Reader>();
    if (!m_reader->open(path)) {
        if (error)
            *error = m_reader->error();
        m_reader.reset();
        return false;
    }
    m_path = path;
    m_index = 0;
    m_published = 0;
    m_batch = 0;
    m_waitingFor = 0;
    m_hasTimes = false;
    m_firstNs = m_lastNs = m_mediaNs = m_nextNs = 0;
    int chunks = kReadChunksPerTick;
    readNext(chunks);
    if (m_atEnd) {
        if (error)
            *error = this->error();
        m_reader.reset();
        return false;
    }
    return true;
}

// Lee la fila siguiente y calcula su tiempo de reproducción.
void ReplaySource::readNext(int& chunksLeft)
{
    SensorData s;
    const auto status = m_reader->nextWithin(s, chunksLeft);
    if (status != TelemetryCsv::Reader::ReadStatus::Row) {
        m_hasNext = false;
        m_atEnd = status == TelemetryCsv::Reader::ReadStatus::End;
        return;
    }
    ++m_index;
    if (m_index == 1)
        m_hasTimes = s.rxUtcMs != 0;   // samples-v1 con hora de recepción
    qint64 t = 0;
    if (m_hasTimes && s.rxUtcMs != 0)
        t = std::max<qint64>(0, s.rxMonoNs);
    else if (m_index > 1)
        t = m_nextNs + std::min(kNominalPeriodNs, kMaxClock - m_nextNs);
    if (m_index > 1 && t < m_nextNs)
        t = m_nextNs;   // nunca hacia atrás (archivo editado o unido a mano)
    s.rxMonoNs = t;
    // Los formatos anteriores no guardan la secuencia: número de fila, como en
    // el conversor. Con seq = 0 en todas, el contrato v1 anunciaba una sesión
    // nueva por cada muestra (la secuencia «no avanzaba»).
    if (s.seq == 0)
        s.seq = uint64_t(m_index);
    s.replayed = true;   // contrato v1: mode = "replay" (DAT-16)
    m_next = s;
    m_nextNs = t;
    m_hasNext = true;
    if (m_index == 1)
        m_firstNs = m_lastNs = m_mediaNs = t;
}

void ReplaySource::start()
{
    if (!m_reader || m_active)
        return;
    m_active = true;
    m_wall.start();
    m_lastWallNs = 0;
    m_mediaNs = m_firstNs;
    m_timer->start();
}

void ReplaySource::stop()
{
    m_timer->stop();
    m_active = false;
    m_reader.reset();
    m_hasNext = false;
    m_atEnd = false;
    m_waitingFor = 0;
}

void ReplaySource::setSpeed(double factor)
{
    m_speed = std::isfinite(factor) ? std::max(0.0, factor) : 0.0;
}

void ReplaySource::setPaused(bool paused)
{
    m_paused = paused;
}

void ReplaySource::acknowledge(quint64 batch)
{
    if (batch != m_waitingFor)
        return;
    m_waitingFor = 0;
    // A «Máx» el siguiente lote sale en cuanto la interfaz confirma el anterior,
    // sin esperar al temporizador. Encolado: nunca recursivo.
    if (m_active && !m_paused && m_speed <= 0.0)
        QMetaObject::invokeMethod(this, &ReplaySource::tick, Qt::QueuedConnection);
}

TelemetryCsv::Format ReplaySource::format() const
{
    return m_reader ? m_reader->format() : TelemetryCsv::Format::Unknown;
}

double ReplaySource::positionSeconds() const
{
    return double(m_lastNs - m_firstNs) / 1e9;
}

int ReplaySource::percent() const
{
    if (!m_reader || m_reader->totalBytes() <= 0)
        return m_active ? 0 : 100;
    return int(std::min<qint64>(100, m_reader->bytesRead() * 100 / m_reader->totalBytes()));
}

int ReplaySource::skippedLines() const
{
    return m_reader ? m_reader->skippedLines() : 0;
}

QString ReplaySource::error() const
{
    if (m_reader && !m_reader->error().isEmpty())
        return m_reader->error();
    if (m_atEnd && m_published == 0 && !m_hasNext)
        return QStringLiteral("El archivo no contiene filas de datos legibles");
    return {};
}

void ReplaySource::tick()
{
    if (!m_active)
        return;
    const qint64 wall = m_wall.nsecsElapsed();
    // Como mucho 100 ms por paso: tras un bloqueo el reloj no salta.
    const qint64 dt = std::min<qint64>(wall - m_lastWallNs, 100000000);
    m_lastWallNs = wall;
    if (m_paused || m_waitingFor != 0)
        return;   // reloj detenido: en pausa o esperando a la interfaz

    int chunks = kReadChunksPerTick;
    if (!m_hasNext && !m_atEnd)
        readNext(chunks);
    const bool fastest = m_speed <= 0.0;
    if (!fastest) {
        const double advance = double(dt) * m_speed;
        const qint64 room = kMaxClock - m_mediaNs;
        m_mediaNs += advance >= double(room) ? room : qint64(advance);
    }
    int n = 0;
    while (m_hasNext && n < kBatchRows && (fastest || m_nextNs <= m_mediaNs)) {
        const SensorData s = m_next;
        m_lastNs = m_nextNs;
        ++m_published;
        ++n;
        readNext(chunks);
        emit sampleReady(s);
    }
    if (fastest)
        m_mediaNs = m_lastNs;
    if (n > 0) {
        ++m_batch;
        if (m_flowControl)
            m_waitingFor = m_batch;
        emit batchPublished(m_batch);
    }
    if (m_atEnd) {
        m_timer->stop();
        m_active = false;
        emit finished(m_published);
    }
}
