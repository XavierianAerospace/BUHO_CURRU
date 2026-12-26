#ifndef DATATOPIC_H
#define DATATOPIC_H

#include <QObject>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QList>

class QTimer;
class TelemetryBus;
struct SensorData;

// Publicador TCP de telemetría para los visores Python: una línea de texto
// (SensorData::serialize) por muestra.
//
// Etapa 1 (SEG-01): escucha SOLO en 127.0.0.1:5000 salvo que se pida otra
// dirección con BUHO_TOPIC_BIND (sin autenticación; el modo LAN con token es
// trabajo pendiente). BUHO_TOPIC_PORT cambia el puerto. Máximo kMaxClients.
//
// Etapa 2: es un adaptador del TelemetryBus (ya no un singleton): lo crea la raíz
// de composición y se suscribe al bus. Las vistas reciben las muestras del bus,
// no de este texto. Un cliente que no lee no hace crecer la memoria: si tiene
// más de kMaxPendingBytes sin enviar, sus mensajes se descartan y se cuentan
// (COM-04).
//
// Formatos (Etapa 2, COM-03):
//   - LegacyCsv: el texto de siempre (SensorData::serialize), para los visores
//     actuales en el puerto topic.port (5000);
//   - JsonV1: el contrato v1 (core/telemetry/TelemetryV1.h, ICD §5) en
//     topic.v1Port (5010): hello al conectarse, session_started, telemetry y un
//     heartbeat por segundo.
class DataTopic : public QObject {
    Q_OBJECT
public:
    static constexpr int kMaxClients = 8;
    static constexpr qint64 kMaxPendingBytes = 1024 * 1024;
    static constexpr int kHeartbeatMs = 1000;

    enum class Format { LegacyCsv, JsonV1 };

    // Dirección y puerto del entorno (BUHO_TOPIC_BIND, BUHO_TOPIC_PORT).
    explicit DataTopic(TelemetryBus* bus, QObject* parent = nullptr);
    // Etapa 2: dirección y puerto de AppConfig (topic.bind, topic.port). Una
    // dirección no válida se sustituye por 127.0.0.1 con un aviso.
    DataTopic(TelemetryBus* bus, const QString& bind, quint16 port, QObject* parent = nullptr);
    DataTopic(TelemetryBus* bus, const QString& bind, quint16 port, Format format, QObject* parent = nullptr);
    ~DataTopic() override;

    Format format() const { return m_format; }

    // Envía una línea (sin '\n') a todos los clientes conectados.
    void publish(const QString& line);

    // Configuración leída del entorno (sin abrir ningún puerto).
    static QHostAddress configuredAddress();
    static quint16 configuredPort();
    static QHostAddress parseBindAddress(const QString& bind);

    // Diagnóstico
    bool isListening() const;
    QHostAddress serverAddress() const;
    quint16 serverPort() const;
    int clientCount() const;
    quint64 droppedMessages() const { return m_dropped; }

private slots:
    void onNewConnection();
    void onClientDisconnected();

private:
    void listenOn(const QHostAddress& address, quint16 port);
    void sendToAll(const QByteArray& message);
    void onSampleV1(const SensorData& sample);
    void onSessionOpened(const QString& sessionId);
    void onHeartbeat();

    QTcpServer* m_tcpServer;
    QList<QTcpSocket*> m_clients;
    quint64 m_dropped = 0;

    // Contrato v1
    Format m_format = Format::LegacyCsv;
    QTimer* m_heartbeat = nullptr;
    QString m_session;          // sesión actual (UUID); cambia al reiniciar o al reproducir
    QByteArray m_lastFlight;   // último mensaje «flight»
    QString m_diskSession;      // session_id de manifest.json; vacío si no hay
    bool m_replay = false;
    quint64 m_lastSeq = 0;
    int m_samplesThisSecond = 0;
    QElapsedTimer m_sinceLastSample;
};

#endif // DATATOPIC_H
