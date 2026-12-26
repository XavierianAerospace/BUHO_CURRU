#ifndef SENSORMANAGER_H
#define SENSORMANAGER_H

#include "AcquisitionWorker.h"
#include "core/telemetry/SensorData.h"

#include <QObject>
#include <QString>
#include <QThread>

#include <vector>

class TelemetryBus;

// Servicio de adquisición para la interfaz (Etapa 2, ARQ-01).
//
// La adquisición (serie -> parser -> calidad -> sesión -> bus) corre en un hilo
// propio dentro de AcquisitionWorker. Esta fachada vive en el hilo de la GUI,
// conserva la API anterior y es segura desde ese hilo: las consultas devuelven
// el estado replicado por señales y las órdenes se ejecutan en el hilo de
// adquisición (las que devuelven un resultado esperan a que termine).
//
// Antes de start() no hay hilo: el trabajador se usa directamente en el hilo que
// creó la fachada (así lo usan las pruebas que no necesitan hilos).
class SensorManager : public QObject {
    Q_OBJECT

public:
    enum LinkState {
        Closed = AcquisitionWorker::Closed,
        Opening = AcquisitionWorker::Opening,
        Open = AcquisitionWorker::Open,
        Reconnecting = AcquisitionWorker::Reconnecting
    };

    explicit SensorManager(TelemetryBus* bus, QObject* parent = nullptr);
    ~SensorManager() override;

    // Puerto y velocidad iniciales (AppConfig). Solo antes de start().
    void setSerialDefaults(const QString& portName, int baud);
    // Reglas de calidad (AppConfig, sección quality). Solo antes de start().
    void setQualityRules(const QualityRules& rules);
    // Operador del manifiesto de cada sesión (session.operator); vale desde la
    // siguiente sesión.
    void setSessionOperator(const QString& name);
    // Anota un evento en la sesión abierta sin esperar al hilo de adquisición.
    void logEvent(const QString& type, const QJsonObject& data = {});
    QString sessionId() const;
    // Arranca el hilo de adquisición y abre el puerto configurado.
    void start();
    bool isThreaded() const { return m_started; }
    // Hilo donde corre la adquisición (diagnóstico y pruebas).
    QThread* acquisitionThread() const;

    // Inyecta una línea como si llegara del puerto (pruebas y simuladores).
    void processRawData(const QByteArray& line);

    std::vector<SensorData> getVectorData() const;   // copia
    quint64 acceptedLines() const;
    quint64 discardedLines() const;
    QString sessionDirectory() const;
    bool isReplaying() const;
    QString lastError() const;
    TelemetryBus* bus() const { return m_bus; }
    QString currentPort() const { return m_port; }
    int currentBaud() const { return m_baud; }
    int linkState() const { return m_link; }

public slots:
    bool setSerial(const QString& portName, int baud = 115200);
    // "Reiniciar": cierra la sesión y vacía el histórico. sessionCleared() llega
    // a la interfaz después de cualquier muestra anterior.
    void clearData();
    void setReceivingEnabled(bool enabled);
    bool isReceivingEnabled() const { return m_receiving; }
    // "Ver antiguos": abre el archivo y empieza a reproducirlo (REN-06). Las
    // muestras llegan después por el bus, a la velocidad elegida.
    bool loadFromCsv(const QString& path);
    void endReplay();
    // 1 = tiempo real; 0 = lo más rápido que acepte la interfaz. Sin esperar al hilo.
    void setReplaySpeed(double factor);
    void setReplayPaused(bool paused);
    // Órdenes a la aviónica (commands.enabled; antes de start()) y su envío, sin
    // esperar: el resultado llega con commandResult.
    void setCommandsEnabled(bool enabled);
    void sendCommand(const QString& command);
    void flushFiles();
    // Cierre ordenado: vacía y cierra los archivos y detiene el hilo. Se llama
    // en aboutToQuit y en el destructor (idempotente).
    void shutdown();
    // Devuelve la vista de diagnóstico por señal. Solo admite una consulta pendiente.
    void requestDiagnostics();

signals:
    void serialReconfigured(QString port, int baud, bool ok);
    void receivingEnabledChanged(bool enabled);
    void sampleProcessed(const SensorData& sample);
    void linkStateChanged(int state, const QString& detail);
    void sessionCleared();
    void replayOpened();
    void replayProgress(qint64 rows, double seconds, int percent);
    void storageError(const QString& error);
    void replayFinished(qint64 rows);
    void replayFailed(const QString& error);
    void commandResult(const QString& command, const QString& result);
    void diagnosticsReady(quint64 accepted, quint64 discarded, const QString& directory, const QString& error);

private:
    // Ejecuta `f` en el hilo de adquisición y espera su resultado. Tras
    // shutdown() con hilo no hace nada (las consultas devuelven valores vacíos).
    template <typename F>
    void runInWorker(F&& f) const;
    // Como runInWorker, pero sin esperar el resultado.
    template <typename F>
    void postToWorker(F&& f);

    TelemetryBus* m_bus = nullptr;
    // En el montón: si el hilo no termina a tiempo se abandona en lugar de
    // destruir un QThread en marcha, que abortaría el proceso.
    QThread* m_thread = nullptr;
    AcquisitionWorker* m_worker = nullptr;
    bool m_started = false;
    bool m_shutdown = false;
    bool m_diagnosticsPending = false;

    // Estado replicado (lo actualizan las señales del trabajador).
    bool m_receiving = true;
    QString m_port;
    int m_baud = 115200;
    int m_link = Closed;
};

#endif // SENSORMANAGER_H
