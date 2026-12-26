#include "infrastructure/publish/DataTopic.h"

#include "core/bus/TelemetryBus.h"
#include "core/telemetry/TelemetryV1.h"

#include <QDateTime>
#include <QDebug>
#include <QTimer>
#include <QUuid>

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

DataTopic::DataTopic(TelemetryBus* bus, const QString& bind, quint16 port, QObject* parent)
    : DataTopic(bus, bind, port, Format::LegacyCsv, parent) {}

DataTopic::DataTopic(TelemetryBus* bus, const QString& bind, quint16 port, Format format, QObject* parent)
    : QObject(parent), m_format(format) {
    m_tcpServer = new QTcpServer(this);
    connect(m_tcpServer, &QTcpServer::newConnection, this, &DataTopic::onNewConnection);
    if (bus && m_format == Format::LegacyCsv) {
        connect(bus, &TelemetryBus::samplePublished, this,
                [this](const SensorData& sample) { publish(sample.serialize()); });
    } else if (bus) {
        connect(bus, &TelemetryBus::sessionOpened, this, &DataTopic::onSessionOpened);
        connect(bus, &TelemetryBus::samplePublished, this, &DataTopic::onSampleV1);
        connect(bus, &TelemetryBus::flightPublished, this, [this](const QJsonObject& flight) {
            // Con sesión anunciada: el mensaje dice de qué vuelo es. Se guarda para
            // que un visor que se conecta tarde vea la rampa y la última posición.
            if (m_session.isEmpty())
                return;
            m_lastFlight = TelemetryV1::flight(flight, m_session);
            sendToAll(m_lastFlight);
        });
        m_heartbeat = new QTimer(this);
        connect(m_heartbeat, &QTimer::timeout, this, &DataTopic::onHeartbeat);
        m_heartbeat->start(kHeartbeatMs);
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
    sendToAll((line + "\n").toUtf8());
}

// La sesión en vivo lleva el identificador de la que se guarda en disco (así un
// consumidor del puerto 5010 encuentra su carpeta); una reproducción, uno propio.
void DataTopic::onSessionOpened(const QString& sessionId) {
    m_diskSession = sessionId;
    if (!m_replay)
        m_session.clear();   // la próxima muestra en vivo abre la sesión nueva
}

// Una sesión nueva empieza con el primer dato, tras "Reiniciar" (la secuencia
// vuelve a empezar) o al pasar de datos en vivo a una reproducción o al revés.
void DataTopic::onSampleV1(const SensorData& sample) {
    if (m_session.isEmpty() || sample.replayed != m_replay || sample.seq <= m_lastSeq) {
        m_replay = sample.replayed;
        m_session = !m_replay && !m_diskSession.isEmpty() ? m_diskSession
                                                          : QUuid::createUuid().toString(QUuid::WithoutBraces);
        sendToAll(TelemetryV1::sessionStarted(m_session, m_replay, QDateTime::currentDateTimeUtc()));
    }
    m_lastSeq = sample.seq;
    ++m_samplesThisSecond;
    m_sinceLastSample.start();
    sendToAll(TelemetryV1::telemetry(sample, m_session));
}

void DataTopic::onHeartbeat() {
    const qint64 age = m_sinceLastSample.isValid() ? m_sinceLastSample.elapsed() : -1;
    sendToAll(TelemetryV1::heartbeat(QDateTime::currentDateTimeUtc(), m_session,
                                     m_samplesThisSecond * 1000.0 / kHeartbeatMs, age,
                                     int(m_clients.size()), m_dropped));
    m_samplesThisSecond = 0;
}

void DataTopic::sendToAll(const QByteArray& msg) {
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
        if (m_format == Format::JsonV1) {
            client->write(TelemetryV1::hello(QDateTime::currentDateTimeUtc(), kHeartbeatMs));
            if (!m_session.isEmpty())
                client->write(TelemetryV1::sessionStarted(m_session, m_replay, QDateTime::currentDateTimeUtc()));
            if (!m_session.isEmpty() && !m_lastFlight.isEmpty())
                client->write(m_lastFlight);
            client->flush();
        }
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
