// Prueba de humo del mapa offline REAL (Etapa 2, ARQ-03, COM-12). OPCIONAL.
//
// Lanza Source_Files/PyWindow/main.py en modo --headless (Flask + TileServer-GL,
// sin ventana) con ProcessSupervisor y la misma especificación que usa la
// aplicación. Comprueba que responde en sus puertos dinámicos y que al
// detenerlo muere todo su árbol (python, el .cmd de TileServer-GL y node.exe).
//
// Necesita Python con Flask, TileServer-GL instalado (sin npx: no descarga nada)
// y un .mbtiles. Solo se ejecuta con BUHO_MAP_SMOKE=1; si no, se omite.
#include "ExternalViewers.h"
#include "core/config/AppConfig.h"

#include <QEventLoop>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#ifdef Q_OS_WIN
#include <windows.h>
#include <tlhelp32.h>
#endif

namespace {

// Todo lo auxiliar es de Windows: en los demás sistemas la prueba se omite.
#ifdef Q_OS_WIN
bool portOpen(quint16 port)
{
    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, port);
    return socket.waitForConnected(500);
}

struct HttpResponse {
    int status;
    QByteArray body;
    QString error;
};

HttpResponse httpGet(quint16 port, const QString& path)
{
    QNetworkAccessManager network;
    network.setProxy(QNetworkProxy::NoProxy);
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(port).arg(path)));
    QNetworkReply* reply = network.get(request);
    QEventLoop loop;
    QTimer deadline;
    deadline.setSingleShot(true);
    QObject::connect(&deadline, &QTimer::timeout, reply, &QNetworkReply::abort);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    deadline.start(8000);
    if (!reply->isFinished())
        loop.exec();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError)
        return {status, {}, reply->errorString()};
    return {status, reply->readAll(), {}};
}

QList<qint64> descendantsOf(qint64 root)
{
    QMultiHash<qint64, qint64> children;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return {};
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry))
        children.insert(entry.th32ParentProcessID, entry.th32ProcessID);
    CloseHandle(snapshot);
    QList<qint64> out;
    QList<qint64> pending{root};
    while (!pending.isEmpty()) {
        const qint64 pid = pending.takeFirst();
        const QList<qint64> kids = children.values(pid);
        for (qint64 kid : kids) {
            if (!out.contains(kid) && kid != root) {
                out << kid;
                pending << kid;
            }
        }
    }
    return out;
}

bool processAlive(qint64 pid)
{
    HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, DWORD(pid));
    if (!h)
        return false;
    const bool alive = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    CloseHandle(h);
    return alive;
}
#endif

} // namespace

class TestOfflineMapSmoke : public QObject
{
    Q_OBJECT

private slots:
    void headlessMapAnswersAndItsWholeTreeStops()
    {
        if (qEnvironmentVariable("BUHO_MAP_SMOKE") != "1")
            QSKIP("Prueba opcional: BUHO_MAP_SMOKE=1 (necesita Python, TileServer-GL y un .mbtiles)");
#ifndef Q_OS_WIN
        QSKIP("Solo Windows (árbol de procesos con Job Objects)");
#else
        const AppConfig config = AppConfig::load({}, nullptr);
        const ExternalViewers::OfflineMap map = ExternalViewers::findOfflineMap(config);
        if (!map.problem.isEmpty())
            QSKIP(qPrintable(map.problem));

        QTemporaryDir logs;
        ProcessSupervisor::Spec spec =
            ExternalViewers::offlineMapSpec(map, "127.0.0.1", 5999, config.mapMbtiles(), logs.path());
        spec.arguments << "--headless";
        spec.restart = ProcessSupervisor::RestartPolicy::Never;
        const quint16 flask = spec.environment.value("FRECCIA_FLASK_PORT").toUShort();
        const quint16 tiles = spec.environment.value("FRECCIA_TILESERVER_PORT").toUShort();

        ProcessSupervisor supervisor;
        QVERIFY(supervisor.start(spec));
        auto log = [&] {
            QFile f(spec.logFile);
            return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString("(sin registro)");
        };
        // main.py espera a TileServer-GL (hasta 120 s) y después arranca Flask.
        QElapsedTimer started;
        started.start();
        const QString readyMessage = QStringLiteral("Mapa disponible en http://127.0.0.1:%1").arg(flask);
        while (!log().contains(readyMessage) && started.elapsed() < 180000 &&
               supervisor.state("mapa") == ProcessSupervisor::Running)
            QTest::qWait(200);
        QVERIFY2(log().contains(readyMessage), qPrintable("El mapa no anunció su arranque:\n" + log()));
        const HttpResponse page = httpGet(flask, QStringLiteral("/"));
        QVERIFY2(page.status == 200 && page.error.isEmpty(),
                 qPrintable(QStringLiteral("Mapa HTTP %1 (%2)\n%3").arg(page.status).arg(page.error, log())));
        qInfo("mapa listo en %lld ms (Flask %u, TileServer-GL %u)", qint64(started.elapsed()), flask, tiles);

        QVERIFY2(page.body.contains("127.0.0.1:" + QByteArray::number(tiles)),
                 "la página no usa el TileServer-GL dinámico");
        const HttpResponse health = httpGet(tiles, QStringLiteral("/health"));
        QVERIFY2(health.status == 200 && health.error.isEmpty(), qPrintable(health.error));
        const HttpResponse tile = httpGet(flask, QStringLiteral("/tile/0/0/0.png"));
        QVERIFY2(tile.status == 200 && tile.error.isEmpty(), qPrintable(tile.error));
        QVERIFY(tile.body.startsWith(QByteArray::fromHex("89504e470d0a1a0a")));

        const QList<qint64> tree = descendantsOf(supervisor.processId("mapa"));
        QVERIFY2(!tree.isEmpty(), "TileServer-GL debería ser un proceso descendiente");
        qInfo("árbol del mapa: python + %d procesos descendientes", int(tree.size()));

        supervisor.stop("mapa");
        QTRY_VERIFY_WITH_TIMEOUT(supervisor.state("mapa") == ProcessSupervisor::Stopped, 15000);
        for (qint64 pid : tree)
            QTRY_VERIFY2_WITH_TIMEOUT(!processAlive(pid), qPrintable(QString("PID %1 sigue vivo").arg(pid)), 5000);
        QVERIFY(!portOpen(flask));
        QVERIFY(!portOpen(tiles));
#endif
    }
};

QTEST_GUILESS_MAIN(TestOfflineMapSmoke)
#include "tst_offline_map_smoke.moc"
