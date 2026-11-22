#ifndef ACQUISITIONWORKER_H
#define ACQUISITIONWORKER_H

#include "core/telemetry/SensorData.h"
#include "infrastructure/serial/SerialReader.h"
#include "core/quality/DataCleaner.h"
#include "infrastructure/storage/SessionWriter.h"

#include <vector>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QString>

class QTimer;
class TelemetryBus;

// Adquisición: puerto serie -> parser estricto -> calidad -> persistencia -> publicación.
//
// Cada línea recibida (válida o no) queda en raw.log; cada muestra aceptada, en
// samples.csv con precisión completa, y se publica en el TelemetryBus. Los
// archivos se vacían cada segundo y se cierran con shutdown() o con "Reiniciar".
//
// Etapa 2 (ARQ-01): este objeto vive en el hilo de adquisición. La interfaz no lo
// usa directamente sino a través de SensorManager, que hace de fachada segura.
// COM-05: el enlace serie tiene estados (cerrado, abriendo, abierto,
// reconectando) y se reabre solo, con espera creciente, si el puerto falla.
class AcquisitionWorker : public QObject {
    Q_OBJECT

public:
    enum LinkState { Closed = 0, Opening = 1, Open = 2, Reconnecting = 3 };

    // Publica cada muestra aceptada en `bus` (inyección por constructor).
    explicit AcquisitionWorker(TelemetryBus* bus, QObject* parent = nullptr);
    ~AcquisitionWorker();

    // Entrada cruda desde SerialReader (una línea, con su terminador).
    void processRawData(const QByteArray& line);

    // Histórico de muestras de la sesión (o del archivo reproducido).
    const std::vector<SensorData>& getVectorData() const { return vectorData; }

    quint64 acceptedLines() const { return m_accepted; }
    quint64 discardedLines() const { return m_discarded; }
    QString sessionDirectory() const { return m_session.directory(); }
    bool isReplaying() const { return m_replaying; }
    TelemetryBus* bus() const { return m_bus; }
    QString currentPort() const { return currentPort_; }
    int currentBaud() const { return currentBaud_; }
    QString lastError() const { return m_lastError; }
    LinkState linkState() const { return m_link; }
    int reconnectDelayMs() const { return m_retryMs; }

    // Puerto y velocidad con los que start() abrirá el enlace (serial.port y
    // serial.baud de AppConfig). No abre nada.
    void setSerialDefaults(const QString& portName, int baud);

    // Reglas de calidad (sección quality de AppConfig). Se aplican desde la
    // siguiente muestra con el historial vacío; el manifiesto de cada sesión
    // guarda las que se usaron.
    void setQualityRules(const QualityRules& rules);
    const QualityRules& qualityRules() const { return cleaner.rules(); }
    // Operador que figura en el manifiesto de cada sesión (session.operator).
    void setSessionOperator(const QString& name) { m_operator = name.trimmed(); }
    QString sessionId() const { return m_session.sessionId(); }

public slots:
    // Abre el puerto configurado; si falla, reintenta. Antes lo hacía el
    // constructor a los 200 ms, siempre con COM3.
    void start();

    // Reconfigurar puerto/baud en caliente. Si no se puede abrir, se reintenta
    // con ese puerto (el usuario lo eligió) y el estado queda en Reconnecting.
    bool setSerial(const QString& portName, int baud = 115200);

    // "Reiniciar": cierra la sesión y vacía el histórico. No publica ningún dato.
    void clearData();

    // Habilitar/deshabilitar la recepción. Con la recepción deshabilitada las
    // líneas se siguen guardando en raw.log con estado "ignored".
    void setReceivingEnabled(bool enabled);
    bool isReceivingEnabled() const { return receivingEnabled_; }

    // "Ver antiguos": reproduce un CSV (formato v1 o anterior). Si el archivo no
    // se puede leer devuelve false sin cambiar el estado de recepción.
    bool loadFromCsv(const QString& path);
    // Fin de la reproducción: restaura el estado de recepción previo.
    void endReplay();

    // Cierre ordenado: detiene reintentos y puerto, vacía y cierra los archivos.
    void shutdown();

    // Anota un evento en events.jsonl de la sesión abierta (p. ej. la grabación,
    // que lleva WindowManager). Sin sesión abierta no se anota.
    void logEvent(const QString& type, const QJsonObject& data);

signals:
    // UI: notificar reconfiguración del puerto
    void serialReconfigured(QString port, int baud, bool ok);
    // Estado real de la recepción (UI-04).
    void receivingEnabledChanged(bool enabled);
    // Cada muestra aceptada en vivo, con precisión completa (grabación REC).
    void sampleProcessed(const SensorData& sample);
    // Estado del enlace serie (LinkState) y detalle legible.
    void linkStateChanged(int state, const QString& detail);
    // "Reiniciar" terminado: llega a la interfaz después de cualquier muestra previa.
    void sessionCleared();

private:
    void openSessionIfNeeded(const QDateTime& nowUtc);
    void closeSession(const char* reason);
    void logRaw(const char* status, const QByteArray& payload);
    void openPort();
    void scheduleReconnect(const QString& reason);
    void setLink(LinkState state, const QString& detail);
    void onLinkError(const QString& message, bool fatal);

    TelemetryBus* m_bus = nullptr;
    SerialReader* m_serialReader = nullptr;
    std::vector<SensorData> vectorData;
    DataCleaner cleaner;
    SessionWriter m_session;
    QTimer* m_flushTimer = nullptr;
    QTimer* m_reconnectTimer = nullptr;
    LinkState m_link = Closed;
    int m_retryMs = 1000;
    static constexpr int kMaxRetryMs = 8000;
    QElapsedTimer m_sessionClock;

    bool m_sessionActive = false;   // sesión lógica en curso (aunque no se pueda escribir)
    quint64 m_seq = 0;
    quint64 m_accepted = 0;
    quint64 m_discarded = 0;

    // Config actual del puerto
    QString currentPort_ = QString();
    int     currentBaud_ = 115200;

    bool receivingEnabled_ = true;
    bool m_replaying = false;
    bool m_receivingBeforeReplay = true;
    QString m_lastError;
    QString m_operator;
};

#endif // ACQUISITIONWORKER_H
