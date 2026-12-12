// DataTopic real (src/infrastructure/publish/DataTopic.cpp).
//
// Etapa 1 (SEG-01): escucha solo en 127.0.0.1, así que el servidor real se prueba
// sin disparar el aviso del Firewall de Windows (puerto libre: BUHO_TOPIC_PORT=0).
// Etapa 2: ya no es un singleton; es un adaptador suscrito al TelemetryBus, con
// límite de datos pendientes por cliente lento (COM-04).
#include "BuhoTestSupport.h"
#include "infrastructure/publish/DataTopic.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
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

    // COM-03: el contrato v1 por TCP. Al conectarse, hello; con el primer dato,
    // session_started y telemetry; cada segundo, heartbeat; si la secuencia vuelve
    // a empezar ("Reiniciar"), otra sesión.
    void jsonV1ContractOverTcp()
    {
        TelemetryBus bus;
        DataTopic v1(&bus, QStringLiteral("127.0.0.1"), 0, DataTopic::Format::JsonV1);
        QVERIFY(v1.isListening());
        QTcpSocket client;
        client.connectToHost(QHostAddress::LocalHost, v1.serverPort());
        QVERIFY(client.waitForConnected(5000));
        auto next = [&client](const QString& skipType = QString()) {
            for (;;) {
                if (!QTest::qWaitFor([&client] { return client.canReadLine(); }, 3000))
                    return QJsonObject();
                const QJsonObject m = QJsonDocument::fromJson(client.readLine()).object();
                if (m.value("type").toString() != skipType)
                    return m;
            }
        };

        const QJsonObject hello = next();
        QCOMPARE(hello.value("type").toString(), QString("hello"));
        QCOMPARE(hello.value("v").toInt(), 1);

        bus.publish(sample(0));   // seq 1
        const QJsonObject started = next("heartbeat");
        QCOMPARE(started.value("type").toString(), QString("session_started"));
        QCOMPARE(started.value("mode").toString(), QString("live"));
        const QString session = started.value("session").toString();
        QVERIFY(!session.isEmpty());
        const QJsonObject first = next("heartbeat");
        QCOMPARE(first.value("type").toString(), QString("telemetry"));
        QCOMPARE(first.value("session").toString(), session);
        QCOMPARE(first.value("seq").toInt(), 1);
        QCOMPARE(first.value("fields").toObject().value("lat").toDouble(), 4.62834567);

        bus.publish(sample(1));   // seq 2: misma sesión
        QCOMPARE(next("heartbeat").value("session").toString(), session);

        QElapsedTimer t;
        t.start();
        QJsonObject beat;
        while (t.elapsed() < 3000 && beat.value("type").toString() != "heartbeat")
            beat = next();
        QCOMPARE(beat.value("type").toString(), QString("heartbeat"));
        QCOMPARE(beat.value("clients").toInt(), 1);
        QCOMPARE(beat.value("session").toString(), session);

        bus.publish(sample(0));   // seq 1 otra vez: "Reiniciar"
        const QJsonObject restarted = next("heartbeat");
        QCOMPARE(restarted.value("type").toString(), QString("session_started"));
        QVERIFY(restarted.value("session").toString() != session);
        client.disconnectFromHost();
    }

    // La sesión en vivo del contrato v1 es la de la carpeta en disco
    // (manifest.json, session_id); una reproducción lleva un identificador propio.
    void jsonV1UsesTheSessionIdOnDisk()
    {
        TelemetryBus bus;
        DataTopic v1(&bus, QStringLiteral("127.0.0.1"), 0, DataTopic::Format::JsonV1);
        QTcpSocket client;
        client.connectToHost(QHostAddress::LocalHost, v1.serverPort());
        QVERIFY(client.waitForConnected(5000));
        const auto nextSession = [&client] {
            for (;;) {
                if (!QTest::qWaitFor([&client] { return client.canReadLine(); }, 3000))
                    return QString("sin respuesta");
                const QJsonObject m = QJsonDocument::fromJson(client.readLine()).object();
                if (m.value("type").toString() == "session_started")
                    return m.value("session").toString();
            }
        };
        bus.announceSession("disco-1");
        bus.publish(sample(0));
        QCOMPARE(nextSession(), QString("disco-1"));

        SensorData old = sample(0);
        old.replayed = true;
        bus.publish(old);
        const QString replay = nextSession();
        QVERIFY(replay != "disco-1" && replay.size() == 36);

        bus.publish(sample(1));                // de vuelta al vivo: la misma sesión en disco
        QCOMPARE(nextSession(), QString("disco-1"));
        bus.announceSession("disco-2");        // «Reiniciar»
        bus.publish(sample(0));
        QCOMPARE(nextSession(), QString("disco-2"));
        client.disconnectFromHost();
    }
};

QTEST_GUILESS_MAIN(TestDataTopic)
#include "tst_datatopic.moc"
