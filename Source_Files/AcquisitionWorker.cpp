#include "AcquisitionWorker.h"
#include "infrastructure/storage/TelemetryCsv.h"
#include "core/telemetry/CommandLink.h"
#include "core/telemetry/TelemetryParser.h"
#include "core/quality/SamplePipeline.h"
#include "core/bus/TelemetryBus.h"
#include "infrastructure/storage/ReplaySource.h"

#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QTimer>

namespace {

const char* linkName(int state)
{
    switch (state) {
    case AcquisitionWorker::Opening: return "opening";
    case AcquisitionWorker::Open: return "open";
    case AcquisitionWorker::Reconnecting: return "reconnecting";
    default: return "closed";
    }
}

} // namespace

AcquisitionWorker::AcquisitionWorker(TelemetryBus* bus, QObject* parent) : QObject(parent), m_bus(bus) {
    m_serialReader = new SerialReader(this);
    connect(m_serialReader, &SerialReader::dataReceived,
            this, &AcquisitionWorker::processRawData);
    // COM-13: líneas de más de 1 KB, descartadas por el troceador; quedan en raw.log.
    connect(m_serialReader, &SerialReader::lineTooLong, this, [this](const QByteArray& head) {
        logRaw("overlong", head);
        ++m_discarded;
    });
    connect(m_serialReader, &SerialReader::partialLine, this,
            [this](const QByteArray& bytes) { logRaw("partial", bytes); });
    connect(m_serialReader, &SerialReader::linkError, this, &AcquisitionWorker::onLinkError);

    // Reproducción de archivos guardados (REN-06): en este mismo hilo.
    m_replay = new ReplaySource(this);
    connect(m_replay, &ReplaySource::sampleReady, this, [this](const SensorData& s) {
        remember(s);
        if (m_bus)
            m_bus->publish(s);
    });
    connect(m_replay, &ReplaySource::batchPublished, this, [this](quint64 batch) {
        emit replayBatchPublished(batch);
        if (!m_replayProgressClock.isValid() || m_replayProgressClock.elapsed() >= 250) {
            m_replayProgressClock.start();
            emit replayProgress(m_replay->rowsPublished(), m_replay->positionSeconds(), m_replay->percent());
        }
    });
    connect(m_replay, &ReplaySource::finished, this, [this](qint64 rows) {
        if (m_replay->skippedLines() > 0)
            qWarning() << "AcquisitionWorker: filas ilegibles omitidas en" << m_replay->path() << ":"
                       << m_replay->skippedLines();
        const QString error = m_replay->error();
        logEvent(QStringLiteral("replay_finished"), {{"rows", rows}, {"completed", error.isEmpty()}});
        if (!error.isEmpty()) {
            m_lastError = error;
            emit replayFailed(error);
            return;
        }
        emit replayProgress(rows, m_replay->positionSeconds(), 100);
        emit replayFinished(rows);
    });

    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, &AcquisitionWorker::openPort);

    m_commandTimer = new QTimer(this);
    m_commandTimer->setSingleShot(true);
    m_commandTimer->setInterval(3000);
    connect(m_commandTimer, &QTimer::timeout, this, [this] { finishCommand("timeout"); });

    // Vaciado periódico de los archivos de la sesión: tras un cierre forzado se
    // pierde como máximo el último segundo (DAT-03).
    m_flushTimer = new QTimer(this);
    m_flushTimer->setInterval(1000);
    connect(m_flushTimer, &QTimer::timeout, this, [this]() { m_session.flush(); });

#ifdef Q_OS_WIN
    currentPort_ = "COM3";
#else
    currentPort_ = "/dev/pts/3";
#endif
    currentBaud_ = 115200;
}

void AcquisitionWorker::setSerialDefaults(const QString& portName, int baud) {
    if (!portName.trimmed().isEmpty())
        currentPort_ = portName.trimmed();
    if (baud > 0)
        currentBaud_ = baud;
}

void AcquisitionWorker::setQualityRules(const QualityRules& rules) {
    cleaner.setRules(rules);
}

void AcquisitionWorker::start() {
    m_retryMs = 1000;
    openPort();
}

void AcquisitionWorker::setLink(LinkState state, const QString& detail) {
    if (m_link == state)
        return;
    m_link = state;
    logEvent(QStringLiteral("link"), {{"state", linkName(state)}, {"detail", detail}});
    emit linkStateChanged(state, detail);
}

void AcquisitionWorker::logEvent(const QString& type, const QJsonObject& data) {
    if (m_sessionActive)
        m_session.writeEvent(QDateTime::currentMSecsSinceEpoch(), m_sessionClock.nsecsElapsed(), type, data);
}

void AcquisitionWorker::openPort() {
    setLink(Opening, currentPort_);
    if (m_serialReader->start(currentPort_, currentBaud_)) {
        m_retryMs = 1000;
        setLink(Open, currentPort_);
    } else {
        scheduleReconnect(m_serialReader->errorString());
    }
}

void AcquisitionWorker::scheduleReconnect(const QString& reason) {
    setLink(Reconnecting, QString("%1: %2").arg(currentPort_, reason));
    m_reconnectTimer->start(m_retryMs);
    m_retryMs = qMin(m_retryMs * 2, kMaxRetryMs);
}

void AcquisitionWorker::onLinkError(const QString& message, bool fatal) {
    // Los errores al abrir ya los trata openPort(); aquí solo los del puerto
    // abierto (p. ej. desconexión del USB).
    if (fatal && m_link == Open) {
        qWarning() << "AcquisitionWorker: enlace serie perdido:" << message;
        m_serialReader->stop();
        m_retryMs = 1000;
        scheduleReconnect(message);
    }
}

AcquisitionWorker::~AcquisitionWorker() {
    shutdown();
}

bool AcquisitionWorker::setSerial(const QString& portName, int baud) {
    m_reconnectTimer->stop();
    m_serialReader->stop();
    currentPort_ = portName;
    currentBaud_ = baud;
    m_retryMs = 1000;
    openPort();
    const bool ok = (m_link == Open);
    logEvent(QStringLiteral("serial_reconfigured"), {{"port", portName}, {"baud", baud}, {"ok", ok}});
    emit serialReconfigured(portName, baud, ok);
    return ok;
}

void AcquisitionWorker::openSessionIfNeeded(const QDateTime& nowUtc) {
    if (m_sessionActive)
        return;
    m_sessionActive = true;
    m_seq = 0;
    m_sessionClock.start();
    // DAT-18: manifiesto con el origen y las reglas de calidad de esta sesión.
    SessionWriter::Manifest manifest;
    manifest.source = {{"kind", "serial"}, {"port", currentPort_}, {"baud", currentBaud_}};
    manifest.operatorName = m_operator;
    manifest.rules = cleaner.rules();
    QString error;
    if (m_session.openSession(nowUtc, manifest, &error)) {
        m_flushTimer->start();
        logEvent(QStringLiteral("session_opened"), {{"port", currentPort_}, {"baud", currentBaud_},
                                                    {"link", linkName(m_link)}, {"receiving", receivingEnabled_},
                                                    {"replaying", m_replaying}});
    } else {
        // Sin persistencia la adquisición continúa (las vistas siguen recibiendo
        // datos), pero se informa: nunca se pierde en silencio. Se reintenta en
        // la siguiente sesión, no en cada línea.
        qWarning() << "AcquisitionWorker:" << error;
        m_lastError = error;
        emit storageError(error);
    }
    if (m_bus)
        m_bus->announceSession(m_session.sessionId());
}

void AcquisitionWorker::closeSession(const char* reason) {
    m_flushTimer->stop();
    logEvent(QStringLiteral("session_closed"), {{"reason", reason}});
    m_session.close();
    m_sessionActive = false;
}

void AcquisitionWorker::processRawData(const QByteArray& line) {
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    openSessionIfNeeded(nowUtc);

    SensorData sample;
    sample.seq = ++m_seq;
    sample.rxUtcMs = nowUtc.toMSecsSinceEpoch();
    sample.rxMonoNs = m_sessionClock.nsecsElapsed();

    QByteArray payload = line;
    if (payload.endsWith('\n'))
        payload.chop(1);

    // Respuesta de la aviónica a una orden: no es telemetría.
    if (CommandLink::isReply(payload)) {
        m_session.writeRaw(sample.seq, sample.rxUtcMs, sample.rxMonoNs, "reply", payload);
        const CommandLink::Reply reply = CommandLink::parseReply(payload);
        if (reply.valid && !m_command.isEmpty() && reply.id == m_commandId && reply.command == m_command)
            finishCommand(reply.ok ? "ok" : "rejected");
        return;
    }

    // 0. Bitácora cruda: toda línea recibida, también las que no se procesan (DAT-07).
    if (!receivingEnabled_) {
        m_session.writeRaw(sample.seq, sample.rxUtcMs, sample.rxMonoNs, "ignored", payload);
        return;
    }
    // 1. Parser estricto y 2. calidad: marca inválidos y dudosos sin cambiar
    // ningún valor (DAT-01/04/05/06). El reproceso de raw.log usa la misma función.
    const PipelineResult result = validateLine(payload, sample, cleaner, &m_crcExpected);
    m_session.writeRaw(sample.seq, sample.rxUtcMs, sample.rxMonoNs, parseStatusName(result.status), payload);
    if (!result.accepted()) {
        // Línea vacía, incompleta o ilegible: queda en raw.log, nunca como datos en cero (DAT-08).
        ++m_discarded;
        return;
    }
    ++m_accepted;
    if (!result.errorDetail.empty())
        m_session.writeError(sample, result.errorDetail);

    // 2. Persistencia con precisión completa y tiempos por muestra (DAT-02/09).
    m_session.writeSample(sample);

    // 3. Historial, grabación (REC) y publicación en el bus (vistas y TCP).
    remember(sample);
    emit sampleProcessed(sample);
    if (m_bus)
        m_bus->publish(sample);
}

void AcquisitionWorker::setCommandsEnabled(bool enabled) {
    m_commandsEnabled = enabled;
    m_serialReader->setWritable(enabled);
}

void AcquisitionWorker::sendCommand(const QString& command) {
    if (!m_command.isEmpty()) {   // una a la vez: la anterior aún espera su respuesta
        emit commandResult(command, QStringLiteral("busy"));
        return;
    }
    m_command = command;
    ++m_commandId;
    const QByteArray line = CommandLink::encode(m_commandId, command);
    if (!m_commandsEnabled || line.isEmpty() || m_replaying || !m_serialReader->write(line)) {
        finishCommand("not_sent");
        return;
    }
    logEvent(QStringLiteral("command"), {{"id", m_commandId}, {"command", command}, {"result", "sent"}});
    m_commandTimer->start();
}

void AcquisitionWorker::finishCommand(const char* result) {
    m_commandTimer->stop();
    const QString command = m_command;
    m_command.clear();
    if (CommandLink::allowed().contains(command))
        logEvent(QStringLiteral("command"), {{"id", m_commandId}, {"command", command}, {"result", result}});
    emit commandResult(command, QString::fromLatin1(result));
}

void AcquisitionWorker::logRaw(const char* status, const QByteArray& payload) {
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    openSessionIfNeeded(nowUtc);
    m_session.writeRaw(++m_seq, nowUtc.toMSecsSinceEpoch(), m_sessionClock.nsecsElapsed(), status, payload);
}

void AcquisitionWorker::clearData() {
    closeSession("reset");
    stopReplay(false);
    m_history.clear();
    cleaner.reset();
    m_crcExpected = false;
    m_seq = 0;
    // Sin registro en ceros (DAT-10): el reinicio se comunica a las vistas con
    // sessionCleared, que les llega después de cualquier muestra anterior.
    emit sessionCleared();
}

void AcquisitionWorker::setReceivingEnabled(bool enabled) {
    if (receivingEnabled_ == enabled)
        return;
    receivingEnabled_ = enabled;
    logEvent(QStringLiteral("receiving"), {{"enabled", enabled}});
    emit receivingEnabledChanged(enabled);
}

void AcquisitionWorker::remember(const SensorData& sample)
{
    m_history.push_back(sample);
    while (m_history.size() > kHistoryLimit)
        m_history.pop_front();
}

bool AcquisitionWorker::loadFromCsv(const QString& path)
{
    QString error;
    stopReplay(false);
    if (!m_replay->open(path, &error)) {
        m_lastError = error;
        return false;
    }

    // Detén la recepción en vivo mientras se reproduce y recuerda el estado previo
    // para restaurarlo al salir del modo archivo (UI-04).
    if (!m_replaying) {
        m_receivingBeforeReplay = receivingEnabled_;
        m_replaying = true;
    }
    setReceivingEnabled(false);
    m_history.clear();
    m_replayProgressClock.invalidate();
    logEvent(QStringLiteral("replay_started"),
             {{"file", QFileInfo(path).fileName()}, {"format", TelemetryCsv::formatId(m_replay->format())},
              {"speed", m_replay->speed()}});
    emit replayOpened();
    m_replay->start();
    return true;
}

void AcquisitionWorker::stopReplay(bool completed)
{
    if (!m_replay || !m_replay->isActive())
        return;
    const qint64 rows = m_replay->rowsPublished();
    m_replay->stop();
    logEvent(QStringLiteral("replay_finished"), {{"rows", rows}, {"completed", completed}});
}

void AcquisitionWorker::setReplaySpeed(double factor) {
    m_replay->setSpeed(factor);
}

void AcquisitionWorker::setReplayPaused(bool paused) {
    m_replay->setPaused(paused);
}

void AcquisitionWorker::setReplayFlowControl(bool enabled) {
    m_replay->setFlowControl(enabled);
}

void AcquisitionWorker::acknowledgeReplay(quint64 batch) {
    m_replay->acknowledge(batch);
}

void AcquisitionWorker::endReplay() {
    if (!m_replaying)
        return;
    stopReplay(false);
    m_replaying = false;
    setReceivingEnabled(m_receivingBeforeReplay);
}

void AcquisitionWorker::requestDiagnostics()
{
    emit diagnosticsReady(m_accepted, m_discarded, sessionDirectory(), m_lastError);
}

void AcquisitionWorker::shutdown() {
    stopReplay(false);
    m_reconnectTimer->stop();
    m_serialReader->stop();
    setLink(Closed, QString());
    closeSession("shutdown");
}
