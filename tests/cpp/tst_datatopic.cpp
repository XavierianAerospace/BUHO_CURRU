// DataTopic real (Source_Files/data/DataTopic.cpp) — Etapa 1, SEG-01.
//
// En la Etapa 0 el servidor no se podía probar en los equipos de desarrollo:
// escuchaba en 0.0.0.0:5000 y abrirlo habría disparado el aviso del Firewall de
// Windows. Ahora escucha solo en 127.0.0.1, así que se prueba el servidor real
// (con un puerto asignado por el sistema vía BUHO_TOPIC_PORT=0).
#include "infrastructure/publish/DataTopic.h"

#include <QSignalSpy>
#include <QTcpSocket>
#include <QtTest>

#include <memory>
#include <vector>

class TestDataTopic : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QTcpSocket> connectClient()
    {
        auto c = std::make_unique<QTcpSocket>();
        c->connectToHost(QHostAddress::LocalHost, DataTopic::instance()->serverPort());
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
        QVERIFY(DataTopic::instance()->isListening());
    }

    // SEG-01 invertida: por defecto solo el propio equipo.
    void listensOnlyOnLoopbackByDefault()
    {
        QCOMPARE(DataTopic::instance()->serverAddress(), QHostAddress(QHostAddress::LocalHost));
        QVERIFY(DataTopic::instance()->serverPort() > 0);
    }

    void clientReceivesOneLinePerPublish()
    {
        auto client = connectClient();
        QVERIFY(client);
        QTRY_COMPARE(DataTopic::instance()->clientCount(), 1);
        QSignalSpy published(DataTopic::instance(), &DataTopic::dataPublished);
        DataTopic::instance()->publish("4.62834567,-74.06412345");
        DataTopic::instance()->publish(",-74.06412345");
        QCOMPARE(published.count(), 2);
        QByteArray received;
        QTRY_VERIFY((received += client->readAll()).count('\n') == 2);
        QCOMPARE(received, QByteArray("4.62834567,-74.06412345\n,-74.06412345\n"));
        client->disconnectFromHost();
        QTRY_COMPARE(DataTopic::instance()->clientCount(), 0);
    }

    // Límite de clientes simultáneos: el noveno se desconecta.
    void clientLimitIsEnforced()
    {
        std::vector<std::unique_ptr<QTcpSocket>> clients;
        for (int i = 0; i < DataTopic::kMaxClients; ++i) {
            clients.push_back(connectClient());
            QVERIFY(clients.back());
        }
        QTRY_COMPARE(DataTopic::instance()->clientCount(), DataTopic::kMaxClients);
        auto extra = connectClient();
        QVERIFY(extra);
        QTRY_COMPARE(extra->state(), QAbstractSocket::UnconnectedState);
        QCOMPARE(DataTopic::instance()->clientCount(), DataTopic::kMaxClients);
        disconnectAll(clients);
        QTRY_COMPARE(DataTopic::instance()->clientCount(), 0);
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
};

QTEST_GUILESS_MAIN(TestDataTopic)
#include "tst_datatopic.moc"
