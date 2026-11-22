// DataTopic real (src/infrastructure/publish/DataTopic.cpp).
//
// Etapa 1 (SEG-01): escucha solo en 127.0.0.1, así que el servidor real se prueba
// sin disparar el aviso del Firewall de Windows (puerto libre: BUHO_TOPIC_PORT=0).
// Etapa 2: ya no es un singleton; es un adaptador suscrito al TelemetryBus, con
// límite de datos pendientes por cliente lento (COM-04).
#include "BuhoTestSupport.h"
#include "infrastructure/publish/DataTopic.h"

#include <QTcpSocket>
#include <QtTest>

#include <memory>
#include <vector>

using namespace buho_test;

class TestDataTopic : public QObject
{
    Q_OBJECT

private:
    TelemetryBus m_bus;
    std::unique_ptr<DataTopic> m_topic;

    std::unique_ptr<QTcpSocket> connectClient()
    {
        auto c = std::make_unique<QTcpSocket>();
        c->connectToHost(QHostAddress::LocalHost, m_topic->serverPort());
        if (!c->waitForConnected(5000))
            return nullptr;
        return c;
    }

    static void disconnectAll(std::vector<std::unique_ptr<QTcpSocket>>& clients)
    {
        for (auto& c : clients)
            if (c)
                c->disconnectFromHost();
        clients.clear();
    }

private slots:
    void initTestCase()
    {
        qunsetenv("BUHO_TOPIC_BIND");
        qputenv("BUHO_TOPIC_PORT", "0");   // puerto libre asignado por el sistema
        m_topic = std::make_unique<DataTopic>(&m_bus);
        QVERIFY(m_topic->isListening());
    }

    void cleanupTestCase() { m_topic.reset(); }

    // SEG-01: por defecto solo el propio equipo.
    void listensOnlyOnLoopbackByDefault()
    {
        QCOMPARE(m_topic->serverAddress(), QHostAddress(QHostAddress::LocalHost));
        QVERIFY(m_topic->serverPort() > 0);
    }

    // Lo publicado en el bus llega a cada cliente como una línea de texto.
    void busSamplesReachClientsAsLines()
    {
        auto client = connectClient();
        QVERIFY(client);
        QTRY_COMPARE(m_topic->clientCount(), 1);
        SensorData invalid = sample();
        invalid.latitude = 95.0;
        invalid.invalidMask = fieldBit(SensorField::Latitude);
        m_bus.publish(sample());
        m_bus.publish(invalid);
        const QByteArray expected = (sample().serialize() + "\n" + invalid.serialize() + "\n").toUtf8();
        QByteArray received;
        QTRY_VERIFY((received += client->readAll()).count('\n') == 2);
        QCOMPARE(received, expected);
        client->disconnectFromHost();
        QTRY_COMPARE(m_topic->clientCount(), 0);
    }

    // Límite de clientes simultáneos: el noveno se desconecta.
    void clientLimitIsEnforced()
    {
        std::vector<std::unique_ptr<QTcpSocket>> clients;
        for (int i = 0; i < DataTopic::kMaxClients; ++i) {
            clients.push_back(connectClient());
            QVERIFY(clients.back());
        }
        QTRY_COMPARE(m_topic->clientCount(), DataTopic::kMaxClients);
        auto extra = connectClient();
        QVERIFY(extra);
        QTRY_COMPARE(extra->state(), QAbstractSocket::UnconnectedState);
        QCOMPARE(m_topic->clientCount(), DataTopic::kMaxClients);
        disconnectAll(clients);
        QTRY_COMPARE(m_topic->clientCount(), 0);
    }

    // COM-04: un cliente que no lee no hace crecer la memoria sin límite; el
    // exceso se descarta y se cuenta.
    void slowClientDoesNotGrowMemoryWithoutBound()
    {
        auto client = connectClient();
        QVERIFY(client);
        QTRY_COMPARE(m_topic->clientCount(), 1);
        const quint64 droppedBefore = m_topic->droppedMessages();
        const QString line(4000, QChar('x'));   // ~4 KB por mensaje
        for (int i = 0; i < 4000 && m_topic->droppedMessages() == droppedBefore; ++i)
            m_topic->publish(line);              // ~16 MB si nada se descartara
        QVERIFY2(m_topic->droppedMessages() > droppedBefore, "se esperaba descartar mensajes del cliente lento");
        client->disconnectFromHost();
        QTRY_COMPARE(m_topic->clientCount(), 0);
    }

    // Configuración por entorno (se lee sin abrir puertos).
    void bindAddressComesFromTheEnvironment()
    {
        qputenv("BUHO_TOPIC_BIND", "192.168.10.20");
        QCOMPARE(DataTopic::configuredAddress(), QHostAddress("192.168.10.20"));
        qputenv("BUHO_TOPIC_BIND", "no-es-una-ip");
        QCOMPARE(DataTopic::configuredAddress(), QHostAddress(QHostAddress::LocalHost));
        qunsetenv("BUHO_TOPIC_BIND");
        QCOMPARE(DataTopic::configuredAddress(), QHostAddress(QHostAddress::LocalHost));
    }

    void portComesFromTheEnvironment()
    {
        qputenv("BUHO_TOPIC_PORT", "5055");
        QCOMPARE(DataTopic::configuredPort(), quint16(5055));
        qputenv("BUHO_TOPIC_PORT", "99999");
        QCOMPARE(DataTopic::configuredPort(), quint16(5000));
        qunsetenv("BUHO_TOPIC_PORT");
        QCOMPARE(DataTopic::configuredPort(), quint16(5000));
    }

    // Etapa 2: la aplicación pasa la dirección y el puerto de AppConfig
    // (topic.bind, topic.port). Una dirección no válida no expone nada en la
    // red: se usa 127.0.0.1.
    void addressAndPortFromTheConfiguration()
    {
        DataTopic invalid(&m_bus, QStringLiteral("no-es-una-ip"), 0);
        QVERIFY(invalid.isListening());
        QCOMPARE(invalid.serverAddress(), QHostAddress(QHostAddress::LocalHost));
        QVERIFY(invalid.serverPort() != 0);

        DataTopic loopback(&m_bus, QStringLiteral("127.0.0.1"), 0);
        QVERIFY(loopback.isListening());
        QCOMPARE(loopback.serverAddress(), QHostAddress(QHostAddress::LocalHost));
    }
};

QTEST_GUILESS_MAIN(TestDataTopic)
#include "tst_datatopic.moc"
