#include "SensorManager.h"
#include "infrastructure/storage/TelemetryCsv.h"
#include "core/telemetry/TelemetryParser.h"
#include "core/bus/TelemetryBus.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QTimer>

SensorManager::SensorManager(TelemetryBus* bus, QObject* parent) : QObject(parent), m_bus(bus) {
    m_serialReader = new SerialReader(this);
    connect(m_serialReader, &SerialReader::dataReceived,
            this, &SensorManager::processRawData);

    // Vaciado periódico de los archivos de la sesión: tras un cierre forzado se
    // pierde como máximo el último segundo (DAT-03).
    m_flushTimer = new QTimer(this);
    m_flushTimer->setInterval(1000);
    connect(m_flushTimer, &QTimer::timeout, this, [this]() { m_session.flush(); });

    // main.cpp crea este objeto con new y no lo destruye: el cierre ordenado se
    // engancha a la salida de la aplicación (DAT-03).
    if (QCoreApplication* app = QCoreApplication::instance())
        connect(app, &QCoreApplication::aboutToQuit, this, &SensorManager::shutdown);

#ifdef Q_OS_WIN
    currentPort_ = "COM3";
#else
    currentPort_ = "/dev/pts/3";
#endif
    currentBaud_ = 115200;

    QTimer::singleShot(200, this, [this]() {
        m_serialReader->start(currentPort_, currentBaud_);
    });
}

SensorManager::~SensorManager() {
    shutdown();
}

bool SensorManager::setSerial(const QString& portName, int baud) {
    bool ok = false;
    try {
        if (m_serialReader) m_serialReader->stop();
        ok = (m_serialReader && m_serialReader->start(portName, baud));
        if (ok) {
            currentPort_ = portName;
            currentBaud_ = baud;
        }
    } catch (...) {
        ok = false;
    }
    emit serialReconfigured(portName, baud, ok);
    return ok;
}

void SensorManager::openSessionIfNeeded(const QDateTime& nowUtc) {
    if (m_sessionActive)
        return;
    m_sessionActive = true;
    m_seq = 0;
    m_sessionClock.start();
    QString error;
    if (m_session.openSession(nowUtc, &error)) {
        m_flushTimer->start();
    } else {
        // Sin persistencia la adquisición continúa (las vistas siguen recibiendo
        // datos), pero se informa: nunca se pierde en silencio. Se reintenta en
        // la siguiente sesión, no en cada línea.
        qWarning() << "SensorManager:" << error;
        m_lastError = error;
    }
}

void SensorManager::closeSession() {
    m_flushTimer->stop();
    m_session.close();
    m_sessionActive = false;
}

void SensorManager::processRawData(const QByteArray& line) {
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
    const ParseResult parsed = parseTelemetryLine(payload, sample);
    m_session.writeRaw(sample.seq, sample.rxUtcMs, sample.rxMonoNs, parseStatusName(parsed.status), payload);
    if (parsed.status != ParseStatus::Ok) {
        // Línea vacía, incompleta o ilegible: queda en raw.log, nunca como datos en cero (DAT-08).
        ++m_discarded;
        return;
    }
    ++m_accepted;

    // 1. Calidad: marca inválidos y atípicos; no cambia ningún valor (DAT-01/04/05/06).
    const std::string errorDetail = cleaner.assess(sample);
    if (!errorDetail.empty())
        m_session.writeError(sample, errorDetail);

    // 2. Persistencia con precisión completa y tiempos por muestra (DAT-02/09).
    m_session.writeSample(sample);

    // 3. Historial, grabación (REC) y publicación en el bus (vistas y TCP).
    vectorData.push_back(sample);
    emit sampleProcessed(sample);
    if (m_bus)
        m_bus->publish(sample);
}

void SensorManager::clearData() {
    closeSession();
    vectorData.clear();
    cleaner.reset();
    m_seq = 0;
    // Sin registro en ceros: el reinicio se comunica a las vistas por
    // WindowManager::dataResetRequested, no como un dato (DAT-10).
}

void SensorManager::setReceivingEnabled(bool enabled) {
    if (receivingEnabled_ == enabled)
        return;
    receivingEnabled_ = enabled;
    emit receivingEnabledChanged(enabled);
}

bool SensorManager::loadFromCsv(const QString& path)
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
    for (const SensorData& s : file.rows) {
        vectorData.push_back(s);
        if (m_bus)
            m_bus->publish(s);
    }
    if (file.skippedLines > 0)
        qWarning() << "SensorManager: filas ilegibles omitidas en" << path << ":" << file.skippedLines;
    return true;
}

void SensorManager::endReplay() {
    if (!m_replaying)
        return;
    m_replaying = false;
    setReceivingEnabled(m_receivingBeforeReplay);
}

void SensorManager::shutdown() {
    closeSession();
}
