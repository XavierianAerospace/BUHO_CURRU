#ifndef MOBILESERVER_H
#define MOBILESERVER_H

#include <QHash>
#include <QHostAddress>
#include <QJsonObject>
#include <QObject>
#include <QStringList>

#include <functional>

class QTcpServer;
class QTcpSocket;

// Vista de solo lectura para el celular: una página y su estado por HTTP en la red
// local. Se abre solo cuando el operador la pide y se cierra con la aplicación.
//
// Seguridad: exige una clave aleatoria de 128 bits, nueva en cada arranque, que va
// en el código QR; solo admite GET de dos rutas; no hay ninguna orden hacia la
// aplicación; limita clientes, tamaño y duración de cada petición. El tráfico va
// sin cifrar: quien pueda escuchar la red local puede verlo.
class MobileServer : public QObject {
    Q_OBJECT

public:
    explicit MobileServer(QObject* parent = nullptr);

    // Estado que se entrega en /state (lo llama en cada petición).
    void setStateProvider(std::function<QJsonObject()> provider) { m_state = std::move(provider); }
    // Textos de la página, según el idioma de la interfaz.
    void setTexts(const QJsonObject& texts) { m_texts = texts; }

    bool start(const QString& bind, quint16 port, QString* error = nullptr);
    void stop();
    bool isRunning() const;
    quint16 port() const;
    QString key() const { return m_key; }
    // Direcciones para el teléfono («http://192.168.1.20:8088/?k=…»), la más probable primero.
    QStringList urls() const;
    int requestsServed() const { return m_served; }

    // De las direcciones de este equipo, las IPv4 de red local, con las privadas primero.
    static QStringList localAddresses(const QList<QHostAddress>& all);

private:
    void onConnection();
    void onReadyRead(QTcpSocket* socket);
    void reply(QTcpSocket* socket, int status, const QByteArray& type, const QByteArray& body);

    static constexpr int kMaxClients = 16;
    static constexpr int kMaxRequestBytes = 8192;
    static constexpr int kTimeoutMs = 10000;

    QTcpServer* m_server = nullptr;
    QHash<QTcpSocket*, QByteArray> m_pending;
    QString m_key;
    QHostAddress m_bind;
    QJsonObject m_texts;
    std::function<QJsonObject()> m_state;
    int m_served = 0;
};

#endif // MOBILESERVER_H
