#ifndef SENSORMANAGER_H
#define SENSORMANAGER_H

#include "core/telemetry/SensorData.h"
#include "infrastructure/serial/SerialReader.h"
#include "core/quality/DataCleaner.h"
#include "infrastructure/storage/SessionWriter.h"

#include <vector>
#include <QElapsedTimer>
#include <QObject>
#include <QString>

class QTimer;
class TelemetryBus;

// Adquisición: puerto serie -> parser estricto -> calidad -> persistencia -> publicación.
//
// Cada línea recibida (válida o no) queda en raw.log; cada muestra aceptada, en
// samples.csv con precisión completa. Los archivos se vacían cada segundo y se
// cierran al salir de la aplicación (aboutToQuit) o con "Reiniciar".
class SensorManager : public QObject {
    Q_OBJECT

public:
    // Publica cada muestra aceptada en `bus` (Etapa 2: inyección por constructor;
    // antes usaba el singleton DataTopic).
    explicit SensorManager(TelemetryBus* bus, QObject* parent = nullptr);
    ~SensorManager();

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

public slots:
    // Reconfigurar puerto/baud en caliente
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

    // Cierre ordenado (vacía y cierra los archivos). Se llama en aboutToQuit.
    void shutdown();

signals:
    // UI: notificar reconfiguración del puerto
    void serialReconfigured(QString port, int baud, bool ok);
    // Estado real de la recepción (UI-04).
    void receivingEnabledChanged(bool enabled);
    // Cada muestra aceptada en vivo, con precisión completa (grabación REC).
    void sampleProcessed(const SensorData& sample);

private:
    void openSessionIfNeeded(const QDateTime& nowUtc);
    void closeSession();

    TelemetryBus* m_bus = nullptr;
    SerialReader* m_serialReader = nullptr;
    std::vector<SensorData> vectorData;
    DataCleaner cleaner;
    SessionWriter m_session;
    QTimer* m_flushTimer = nullptr;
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
};

#endif // SENSORMANAGER_H
