#ifndef DATATOPIC_H
#define DATATOPIC_H

#include <QObject>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QList>

class TelemetryBus;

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
class DataTopic : public QObject {
    Q_OBJECT
public:
    static constexpr int kMaxClients = 8;
    static constexpr qint64 kMaxPendingBytes = 1024 * 1024;

    // Dirección y puerto del entorno (BUHO_TOPIC_BIND, BUHO_TOPIC_PORT).
    explicit DataTopic(TelemetryBus* bus, QObject* parent = nullptr);
    // Etapa 2: dirección y puerto de AppConfig (topic.bind, topic.port). Una
    // dirección no válida se sustituye por 127.0.0.1 con un aviso.
    DataTopic(TelemetryBus* bus, const QString& bind, quint16 port, QObject* parent = nullptr);
    ~DataTopic() override;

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

    QTcpServer* m_tcpServer;
    QList<QTcpSocket*> m_clients;
    quint64 m_dropped = 0;
};

#endif // DATATOPIC_H
