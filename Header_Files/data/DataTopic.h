#ifndef DATATOPIC_H
#define DATATOPIC_H

#include <QObject>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QList>

// Publicador de telemetría por TCP (una línea de texto por muestra) para los
// visores Python.
//
// Etapa 1 (SEG-01): por defecto escucha SOLO en 127.0.0.1:5000. Para recibir
// conexiones de otros equipos hay que pedirlo explícitamente con la variable de
// entorno BUHO_TOPIC_BIND (p. ej. 0.0.0.0), sabiendo que no hay autenticación
// (el modo LAN con token es de la Etapa 2). BUHO_TOPIC_PORT cambia el puerto.
// Como máximo se atienden kMaxClients clientes a la vez.
class DataTopic : public QObject {
    Q_OBJECT
public:
    static constexpr int kMaxClients = 8;

    static DataTopic* instance();

    void publish(const QString& data);

    // Configuración leída del entorno (sin abrir ningún puerto).
    static QHostAddress configuredAddress();
    static quint16 configuredPort();

    // Diagnóstico
    bool isListening() const;
    QHostAddress serverAddress() const;
    quint16 serverPort() const;
    int clientCount() const;

signals:
    void dataPublished(const QString& data);

private slots:
    void onNewConnection();
    void onClientDisconnected();

private:
    explicit DataTopic(QObject* parent = nullptr);
    ~DataTopic();

    static DataTopic* m_instance;
    QTcpServer* m_tcpServer;
    QList<QTcpSocket*> m_clients;
};

#endif // DATATOPIC_H
