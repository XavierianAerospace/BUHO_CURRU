#include "SensorManager.h"

#include <QCoreApplication>
#include <QDebug>
#include <QMetaObject>

SensorManager::SensorManager(TelemetryBus* bus, QObject* parent)
    : QObject(parent), m_bus(bus), m_thread(new QThread), m_worker(new AcquisitionWorker(bus))
{
    m_thread->setObjectName("adquisicion");
    m_port = m_worker->currentPort();
    m_baud = m_worker->currentBaud();

    // Señales del trabajador -> fachada (encoladas cuando hay hilo propio).
    connect(m_worker, &AcquisitionWorker::sampleProcessed, this, &SensorManager::sampleProcessed);
    connect(m_worker, &AcquisitionWorker::sessionCleared, this, &SensorManager::sessionCleared);
    connect(m_worker, &AcquisitionWorker::receivingEnabledChanged, this, [this](bool enabled) {
        m_receiving = enabled;
        emit receivingEnabledChanged(enabled);
    });
    connect(m_worker, &AcquisitionWorker::serialReconfigured, this,
            [this](const QString& port, int baud, bool ok) {
                m_port = port;
                m_baud = baud;
                emit serialReconfigured(port, baud, ok);
            });
    connect(m_worker, &AcquisitionWorker::linkStateChanged, this,
            [this](int state, const QString& detail) {
                m_link = state;
                emit linkStateChanged(state, detail);
            });

    // Reproducción (REN-06): control de flujo. El lote se confirma cuando esta
    // señal llega al hilo de la interfaz, es decir, después de que la interfaz
    // procesó las muestras de ese lote (las dos colas son la misma, en orden).
    connect(m_worker, &AcquisitionWorker::replayBatchPublished, this, [this](quint64 batch) {
        postToWorker([this, batch] { m_worker->acknowledgeReplay(batch); });
    });
    connect(m_worker, &AcquisitionWorker::replayOpened, this, &SensorManager::replayOpened);
    connect(m_worker, &AcquisitionWorker::replayProgress, this, &SensorManager::replayProgress);
    connect(m_worker, &AcquisitionWorker::storageError, this, &SensorManager::storageError);
    connect(m_worker, &AcquisitionWorker::replayFinished, this, &SensorManager::replayFinished);
    connect(m_worker, &AcquisitionWorker::commandResult, this, &SensorManager::commandResult);
    connect(m_worker, &AcquisitionWorker::replayFailed, this, &SensorManager::replayFailed);
    connect(m_worker, &AcquisitionWorker::diagnosticsReady, this,
            [this](quint64 accepted, quint64 discarded, const QString& directory, const QString& error) {
        m_diagnosticsPending = false;
        if (!m_shutdown)
            emit diagnosticsReady(accepted, discarded, directory, error);
    });

    // main.cpp crea este objeto y lo destruye al final; además se cierra en
    // cuanto la aplicación empieza a salir, con el hilo de adquisición aún vivo (DAT-03).
    if (QCoreApplication* app = QCoreApplication::instance())
        connect(app, &QCoreApplication::aboutToQuit, this, &SensorManager::shutdown);
}

SensorManager::~SensorManager()
{
    shutdown();
    delete m_worker;   // solo si nunca hubo hilo; con hilo ya es nullptr
    delete m_thread;   // terminado o nunca iniciado; nullptr si se abandonó
}

template <typename F>
void SensorManager::runInWorker(F&& f) const
{
    if (!m_worker)
        return;   // tras shutdown() con hilo: el trabajador ya se destruyó
    if (!m_started || QThread::currentThread() == m_worker->thread()) {
        f();      // sin hilo propio (o ya dentro de él)
        return;
    }
    QMetaObject::invokeMethod(m_worker, std::forward<F>(f), Qt::BlockingQueuedConnection);
}

template <typename F>
void SensorManager::postToWorker(F&& f)
{
    if (!m_worker)
        return;
    if (!m_started || QThread::currentThread() == m_worker->thread()) {
        f();
        return;
    }
    // Con m_worker como contexto: si el trabajador ya no existe, la orden se descarta.
    QMetaObject::invokeMethod(m_worker, std::forward<F>(f), Qt::QueuedConnection);
}

void SensorManager::setSerialDefaults(const QString& portName, int baud)
{
    if (m_started || !m_worker)
        return;
    m_worker->setSerialDefaults(portName, baud);
    m_port = m_worker->currentPort();
    m_baud = m_worker->currentBaud();
}

void SensorManager::setQualityRules(const QualityRules& rules)
{
    if (m_started || !m_worker)
        return;
    m_worker->setQualityRules(rules);
}

void SensorManager::setSessionOperator(const QString& name)
{
    // Se aplica a la siguiente sesión que se abra (Etapa 4: también en marcha).
    postToWorker([this, name] { m_worker->setSessionOperator(name); });
}

void SensorManager::logEvent(const QString& type, const QJsonObject& data)
{
    postToWorker([this, type, data] { m_worker->logEvent(type, data); });
}

QString SensorManager::sessionId() const
{
    QString id;
    runInWorker([this, &id] { id = m_worker->sessionId(); });
    return id;
}

void SensorManager::start()
{
    if (m_started || m_shutdown || !m_worker)
        return;
    qRegisterMetaType<SensorData>("SensorData");
    // Con hilo propio, la reproducción espera a que la interfaz procese cada lote.
    m_worker->setReplayFlowControl(true);
    m_started = true;
    m_worker->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_thread->start();
    QMetaObject::invokeMethod(m_worker, &AcquisitionWorker::start, Qt::QueuedConnection);
}

QThread* SensorManager::acquisitionThread() const
{
    return m_worker ? m_worker->thread() : nullptr;
}

void SensorManager::processRawData(const QByteArray& line)
{
    runInWorker([this, line] { m_worker->processRawData(line); });
}

std::vector<SensorData> SensorManager::getVectorData() const
{
    std::vector<SensorData> copy;
    runInWorker([this, &copy] { copy = m_worker->getVectorData(); });
    return copy;
}

quint64 SensorManager::acceptedLines() const
{
    quint64 n = 0;
    runInWorker([this, &n] { n = m_worker->acceptedLines(); });
    return n;
}

quint64 SensorManager::discardedLines() const
{
    quint64 n = 0;
    runInWorker([this, &n] { n = m_worker->discardedLines(); });
    return n;
}

QString SensorManager::sessionDirectory() const
{
    QString dir;
    runInWorker([this, &dir] { dir = m_worker->sessionDirectory(); });
    return dir;
}

bool SensorManager::isReplaying() const
{
    bool replaying = false;
    runInWorker([this, &replaying] { replaying = m_worker->isReplaying(); });
    return replaying;
}

QString SensorManager::lastError() const
{
    QString error;
    runInWorker([this, &error] { error = m_worker->lastError(); });
    return error;
}

bool SensorManager::setSerial(const QString& portName, int baud)
{
    bool ok = false;
    runInWorker([this, &ok, portName, baud] { ok = m_worker->setSerial(portName, baud); });
    if (m_worker) {
        // Ya aplicado en el trabajador; la señal encolada confirmará lo mismo.
        m_port = portName;
        m_baud = baud;
    }
    return ok;
}

void SensorManager::clearData()
{
    runInWorker([this] { m_worker->clearData(); });
}

void SensorManager::setReceivingEnabled(bool enabled)
{
    runInWorker([this, enabled] { m_worker->setReceivingEnabled(enabled); });
    m_receiving = enabled;   // la señal encolada confirmará el mismo valor
}

bool SensorManager::loadFromCsv(const QString& path)
{
    bool ok = false;
    runInWorker([this, &ok, path] { ok = m_worker->loadFromCsv(path); });
    if (ok)
        m_receiving = false;
    return ok;
}

void SensorManager::setReplaySpeed(double factor)
{
    postToWorker([this, factor] { m_worker->setReplaySpeed(factor); });
}

void SensorManager::setReplayPaused(bool paused)
{
    postToWorker([this, paused] { m_worker->setReplayPaused(paused); });
}

void SensorManager::setCommandsEnabled(bool enabled)
{
    runInWorker([this, enabled] { m_worker->setCommandsEnabled(enabled); });
}

void SensorManager::sendCommand(const QString& command)
{
    postToWorker([this, command] { m_worker->sendCommand(command); });
}

void SensorManager::flushFiles()
{
    runInWorker([this] { m_worker->flushFiles(); });
}

void SensorManager::endReplay()
{
    bool receiving = m_receiving;
    runInWorker([this, &receiving] {
        m_worker->endReplay();
        receiving = m_worker->isReceivingEnabled();
    });
    m_receiving = receiving;
}

void SensorManager::requestDiagnostics()
{
    if (!m_worker || m_shutdown || m_diagnosticsPending)
        return;
    m_diagnosticsPending = true;
    postToWorker([this] { m_worker->requestDiagnostics(); });
}

void SensorManager::shutdown()
{
    if (m_shutdown)
        return;
    runInWorker([this] { m_worker->shutdown(); });
    m_shutdown = true;
    if (m_started) {
        m_thread->quit();
        if (!m_thread->wait(5000)) {
            qWarning() << "SensorManager: el hilo de adquisición no terminó en 5 s; se abandona";
            m_thread = nullptr;
        }
        m_worker = nullptr;   // se destruye en su hilo (QThread::finished -> deleteLater)
    }
}
