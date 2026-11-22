#include "infrastructure/publish/DataTopic.h"

#include "core/bus/TelemetryBus.h"

#include <QDebug>

QHostAddress DataTopic::parseBindAddress(const QString& text) {
    const QString bind = text.trimmed();
    QHostAddress address(QHostAddress::LocalHost);
    if (!bind.isEmpty() && !address.setAddress(bind)) {
        qWarning() << "DataTopic: la dirección de escucha no es válida:" << bind << "- se usa 127.0.0.1";
        address = QHostAddress(QHostAddress::LocalHost);
    }
    return address;
}

QHostAddress DataTopic::configuredAddress() {
    return parseBindAddress(qEnvironmentVariable("BUHO_TOPIC_BIND"));
}

quint16 DataTopic::configuredPort() {
    const QString text = qEnvironmentVariable("BUHO_TOPIC_PORT").trimmed();
    if (text.isEmpty())
        return 5000;
    bool ok = false;
    const uint port = text.toUInt(&ok);
    if (!ok || port > 65535) {
        qWarning() << "DataTopic: BUHO_TOPIC_PORT no es un puerto válido:" << text << "- se usa 5000";
        return 5000;
    }
    return quint16(port);
}

DataTopic::DataTopic(TelemetryBus* bus, QObject* parent)
    : DataTopic(bus, qEnvironmentVariable("BUHO_TOPIC_BIND"), configuredPort(), parent) {}

DataTopic::DataTopic(TelemetryBus* bus, const QString& bind, quint16 port, QObject* parent) : QObject(parent) {
    m_tcpServer = new QTcpServer(this);
    connect(m_tcpServer, &QTcpServer::newConnection, this, &DataTopic::onNewConnection);
    if (bus) {
        connect(bus, &TelemetryBus::samplePublished, this,
                [this](const SensorData& sample) { publish(sample.serialize()); });
    }
    listenOn(parseBindAddress(bind), port);
}

void DataTopic::listenOn(const QHostAddress& address, quint16 port) {
    if (!m_tcpServer->listen(address, port)) {
        qWarning() << "DataTopic: No se pudo iniciar servidor TCP en" << address.toString() << port
                   << "-" << m_tcpServer->errorString();
    } else {
        qDebug() << "DataTopic: Servidor TCP escuchando en" << address.toString() << m_tcpServer->serverPort();
        if (!address.isLoopback()) {
            qWarning() << "DataTopic: la telemetría queda expuesta en la red (" << address.toString()
                       << ") sin autenticación";
        }
    }
}

DataTopic::~DataTopic() {
    for (QTcpSocket* client : m_clients) {
        client->disconnectFromHost();
    }
}

bool DataTopic::isListening() const { return m_tcpServer && m_tcpServer->isListening(); }

QHostAddress DataTopic::serverAddress() const { return m_tcpServer ? m_tcpServer->serverAddress() : QHostAddress(); }

quint16 DataTopic::serverPort() const { return m_tcpServer ? m_tcpServer->serverPort() : 0; }

int DataTopic::clientCount() const { return int(m_clients.size()); }

void DataTopic::publish(const QString& line) {
    const QByteArray msg = (line + "\n").toUtf8();
    for (QTcpSocket* client : m_clients) {
        if (client->state() != QAbstractSocket::ConnectedState)
            continue;
        if (client->bytesToWrite() > kMaxPendingBytes) {
            // Cliente que no lee: se descarta en lugar de acumular memoria (COM-04).
            ++m_dropped;
            continue;
        }
        client->write(msg);
        client->flush();
    }
}

void DataTopic::onNewConnection() {
    while (m_tcpServer->hasPendingConnections()) {
        QTcpSocket* client = m_tcpServer->nextPendingConnection();
        if (m_clients.size() >= kMaxClients) {
            qWarning() << "DataTopic: límite de" << kMaxClients << "clientes alcanzado; se rechaza"
                       << client->peerAddress().toString();
            client->disconnectFromHost();
            client->deleteLater();
            continue;
        }
        m_clients << client;
        connect(client, &QTcpSocket::disconnected, this, &DataTopic::onClientDisconnected);
        qDebug() << "DataTopic: Nuevo cliente conectado";
    }
}

void DataTopic::onClientDisconnected() {
    QTcpSocket* client = qobject_cast<QTcpSocket*>(sender());
    if (client) {
        m_clients.removeAll(client);
        client->deleteLater();
        qDebug() << "DataTopic: Cliente desconectado";
    }
}
