#include "AcquisitionWorker.h"
#include "infrastructure/storage/TelemetryCsv.h"
#include "core/telemetry/TelemetryParser.h"
#include "core/quality/SamplePipeline.h"
#include "core/bus/TelemetryBus.h"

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
    connect(m_serialReader, &SerialReader::linkError, this, &AcquisitionWorker::onLinkError);

    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, &AcquisitionWorker::openPort);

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
    }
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

    // 0. Bitácora cruda: toda línea recibida, también las que no se procesan (DAT-07).
    if (!receivingEnabled_) {
        m_session.writeRaw(sample.seq, sample.rxUtcMs, sample.rxMonoNs, "ignored", payload);
        return;
    }
    // 1. Parser estricto y 2. calidad: marca inválidos y dudosos sin cambiar
    // ningún valor (DAT-01/04/05/06). El reproceso de raw.log usa la misma función.
    const PipelineResult result = validateLine(payload, sample, cleaner);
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
    vectorData.push_back(sample);
    emit sampleProcessed(sample);
    if (m_bus)
        m_bus->publish(sample);
}

void AcquisitionWorker::logRaw(const char* status, const QByteArray& payload) {
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    openSessionIfNeeded(nowUtc);
    m_session.writeRaw(++m_seq, nowUtc.toMSecsSinceEpoch(), m_sessionClock.nsecsElapsed(), status, payload);
}

void AcquisitionWorker::clearData() {
    closeSession("reset");
    vectorData.clear();
    cleaner.reset();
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

bool AcquisitionWorker::loadFromCsv(const QString& path)
{
    const TelemetryCsv::ReadResult file = TelemetryCsv::readFile(path);
    if (file.rows.empty()) {
        m_lastError = file.error;
        return false;
    }

    // Detén la recepción en vivo mientras se reproduce y recuerda el estado previo
    // para restaurarlo al salir del modo archivo (UI-04).
    if (!m_replaying) {
        m_receivingBeforeReplay = receivingEnabled_;
        m_replaying = true;
    }
    setReceivingEnabled(false);

    vectorData.clear();
    for (SensorData s : file.rows) {
        s.replayed = true;   // contrato v1: mode = "replay"
        vectorData.push_back(s);
        if (m_bus)
            m_bus->publish(s);
    }
    if (file.skippedLines > 0)
        qWarning() << "AcquisitionWorker: filas ilegibles omitidas en" << path << ":" << file.skippedLines;
    return true;
}

void AcquisitionWorker::endReplay() {
    if (!m_replaying)
        return;
    m_replaying = false;
    setReceivingEnabled(m_receivingBeforeReplay);
}

void AcquisitionWorker::shutdown() {
    m_reconnectTimer->stop();
    m_serialReader->stop();
    setLink(Closed, QString());
    closeSession("shutdown");
}
