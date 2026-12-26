// Video con contrapresión (Etapa 5, REN-05; ADR-0011): buzón «el último frame
// gana» y su uso en VideoSubsystem.
//
// La medición con flujos reales (opcional, BUHO_VIDEO_BENCH=1) lanza cuatro
// ffmpeg que emiten 640×360 a 30 fps por UDP y recibe con el VideoSubsystem de
// la aplicación: fps entregados, descartes con la interfaz libre y memoria con
// la interfaz bloqueada 5 s (criterio de REN-05).
#include "FrameMailbox.h"
#include "VideoSubsystem.h"
#include "VideoManager.h"

#include <QElapsedTimer>
#include <QProcess>
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QMutex>
#include <QTemporaryDir>
#include <QScopeGuard>
#include <QThread>
#include <QUdpSocket>
#include <QtTest>

#include <atomic>
#include <memory>
#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#endif

namespace {

double privateMB()
{
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS_EX pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc)))
        return double(pmc.PrivateUsage) / (1024.0 * 1024.0);
#endif
    return -1;
}

QImage frameOf(int value)
{
    QImage img(640, 360, QImage::Format_RGB888);   // ~691 KB, como el receptor
    img.fill(QColor(value % 256, 0, 0));
    return img;
}

// Como antes de la Etapa 5: una señal encolada por frame.
class QueuedForwarder : public QObject
{
    Q_OBJECT
signals:
    void frame(const QImage& image);
};

class Sink : public QObject
{
    Q_OBJECT
public:
    int received = 0;
public slots:
    void onFrame(const QImage&) { ++received; }
};

quint16 freeUdpPort()
{
    QUdpSocket s;
    s.bind(QHostAddress::LocalHost, 0);
    return s.localPort();
}

} // namespace

class TestVideoMailbox : public QObject
{
    Q_OBJECT

private slots:
    void channelStopsInLessThanASecondWithoutVideo()
    {
        const quint16 port = freeUdpPort();
        QVERIFY(port);
        VideoSubsystem video;
        // Sin video nunca llega a ejecutarse: basta con que exista (la CI de Linux no tiene ffmpeg).
        video.setFfmpegPath(QCoreApplication::applicationFilePath());
        video.start(1, port);
        const auto receiverHasBound = [port] {
            QUdpSocket probe;
            return !probe.bind(QHostAddress::LocalHost, port, QUdpSocket::DontShareAddress);
        };
        QTRY_VERIFY_WITH_TIMEOUT(receiverHasBound(), 2000);
        QElapsedTimer elapsed;
        elapsed.start();
        video.stop(1);
        QVERIFY2(elapsed.elapsed() < 1000, qPrintable(QString("%1 ms").arg(elapsed.elapsed())));
        QVERIFY(!receiverHasBound());
    }

    // La imagen mostrada es siempre 640×360; la resolución de la cámara se lee
    // del informe de ffmpeg (líneas reales de ffmpeg 8.1.1 con -loglevel level+info).
    void sourceSizeComesFromTheFfmpegReport()
    {
        QCOMPARE(VideoManager::parseSourceSize(
                     "[in#0/mpegts @ 000001] [info]   Stream #0:0[0x100]: Video: h264 (High) ([27][0][0][0] / 0x001B), "
                     "yuv420p(progressive), 1280x720 [SAR 1:1 DAR 16:9], 30 fps, 30 tbr, 90k tbn"),
                 QSize(1280, 720));
        QCOMPARE(VideoManager::parseSourceSize(
                     "[info]   Stream #0:0[0x100]: Video: h264 (Constrained Baseline) ([27][0][0][0] / 0x001B), yuv420p, 640x480, 30 tbr"),
                 QSize(640, 480));
        QCOMPARE(VideoManager::parseSourceSize("[Parsed_showinfo_2 @ 0001] [info] n:   0 pts: 495000 fmt:yuv420p cl:left sar:1/1 s:1280x720 i:P iskey:1"),
                 QSize(1280, 720));
        QVERIFY(!VideoManager::parseSourceSize("[info]   Stream #0:0: Video: rawvideo (RGB[24] / 0x18424752), rgb24, 640x360 [SAR 1:1]").isValid());
        QVERIFY(!VideoManager::parseSourceSize("[info]   Stream #0:1[0x101]: Audio: aac, 48000 Hz, stereo").isValid());
        QVERIFY(!VideoManager::parseSourceSize("[info] Input #0, mpegts, from 'udp://127.0.0.1:0':").isValid());

        QVERIFY(VideoManager::isProblemLine("[udp @ 0000] [warning] Circular buffer overrun."));
        QVERIFY(VideoManager::isProblemLine("[in#0 @ 0000] [error] Error opening input"));
        QVERIFY(!VideoManager::isProblemLine("[info]   Stream #0:0: Video: h264, 1280x720"));
    }

    // SEG-03: ffmpeg abre el socket en la dirección de video.bind (localaddr).
    // Comprobado con Get-NetUDPEndpoint: 127.0.0.1 -> 127.0.0.1; 0.0.0.0 -> 0.0.0.0.
    void receiverListensOnTheConfiguredAddress()
    {
        const QString local = VideoManager::cliInputUrl("127.0.0.1", 5600);
        QVERIFY(local.startsWith("udp://127.0.0.1:0?localport=5600&localaddr=127.0.0.1&"));
        QVERIFY(VideoManager::cliInputUrl(" 0.0.0.0 ", 5601).contains("localport=5601&localaddr=0.0.0.0&"));
        QVERIFY(VideoManager::cliInputUrl("", 5602).contains("localaddr=127.0.0.1&"));   // vacío: el valor seguro
        for (const char* option : {"buffer_size=1048576", "fifo_size=10000", "overrun_nonfatal=1"})
            QVERIFY(local.contains(QLatin1String(option)));   // las opciones de recepción de antes
    }

    // Sin cámaras no se lanza ffmpeg (antes, un proceso nuevo cada pocos segundos
    // por cámara y miles de errores en el registro). Con el primer paquete, sí.
    // «ffmpeg» es aquí un archivo que no se puede ejecutar: cada intento de
    // lanzarlo deja su aviso.
    void ffmpegIsNotLaunchedUntilVideoArrives()
    {
        QTemporaryDir dir;
        const QString fake = dir.filePath("ffmpeg-falso.txt");
        QFile f(fake);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("no soy un programa");
        f.close();
        static std::atomic<int> launches;
        launches = 0;
        const QtMessageHandler previous = qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& m) {
            if (m.contains("Could not start ffmpeg"))
                ++launches;
        });
        const auto restore = qScopeGuard([&] { qInstallMessageHandler(previous); });

        const quint16 port = freeUdpPort();
        VideoSubsystem video;
        video.setFfmpegPath(fake);
        video.start(1, port);
        QTest::qWait(1500);
        QCOMPARE(launches.load(), 0);

        QUdpSocket camera;
        const QByteArray packet(1316, 'G');
        QTRY_VERIFY_WITH_TIMEOUT((camera.writeDatagram(packet, QHostAddress::LocalHost, port), launches.load() > 0), 5000);
        video.stopAll();
    }

    // SEG-06: la ruta configurada y el ffmpeg junto a la aplicación ganan al del
    // PATH (antes, cualquier ffmpeg.exe de una carpeta del PATH lo suplantaba).
    void ffmpegNextToTheAppWinsOverThePath()
    {
#ifdef Q_OS_WIN
        const QString exeName = QStringLiteral("ffmpeg.exe");
#else
        const QString exeName = QStringLiteral("ffmpeg");
#endif
        const QString bundled = QDir(QCoreApplication::applicationDirPath()).filePath(exeName);
        if (QFileInfo::exists(bundled))
            QSKIP("Ya hay un ffmpeg junto al ejecutable de la prueba");
        QTemporaryDir dir;
        const QString onPath = dir.filePath(exeName);
        {
            QFile f(onPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        // Fuera de Windows, findExecutable solo acepta archivos ejecutables.
        QFile::setPermissions(onPath, QFile::permissions(onPath) | QFileDevice::ExeOwner | QFileDevice::ExeUser);
        const QByteArray oldPath = qgetenv("PATH");
        qputenv("PATH", QDir::toNativeSeparators(dir.path()).toLocal8Bit() + QDir::listSeparator().toLatin1() + oldPath);
        // Limpieza aunque falle una comprobación (un QCOMPARE sale de la función):
        // un ffmpeg.exe vacío junto al ejecutable rompería el video de este árbol.
        const auto cleanup = qScopeGuard([&] {
            QFile::remove(bundled);
            qputenv("PATH", oldPath);
        });
        QCOMPARE(QFileInfo(VideoManager(0, QString()).findFfmpegExecutable()).absoluteFilePath(),
                 QFileInfo(onPath).absoluteFilePath());   // sin otro, el del PATH
        {
            QFile f(bundled);
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QFile::setPermissions(bundled, QFile::permissions(bundled) | QFileDevice::ExeOwner | QFileDevice::ExeUser);
        QCOMPARE(VideoManager(0, QString()).findFfmpegExecutable(), bundled);   // junto a la aplicación, antes
        const QString configured = dir.filePath("elegido.exe");
        QFile(configured).open(QIODevice::WriteOnly);
        QCOMPARE(QFileInfo(VideoManager(0, configured).findFfmpegExecutable()).absoluteFilePath(),
                 QFileInfo(configured).absoluteFilePath());   // la configuración, antes que todo
    }

    // Un frame pendiente como mucho; el nuevo reemplaza al viejo y lo cuenta.
    void lastFrameWins()
    {
        FrameMailbox box;
        QImage out;
        QVERIFY(!box.take(&out));
        QVERIFY(box.put(frameOf(1)));    // vacío: hay que avisar
        QVERIFY(!box.put(frameOf(2)));   // ya había uno: sin aviso, descartado
        QVERIFY(!box.put(frameOf(3)));
        QVERIFY(box.pending());
        QVERIFY(box.take(&out));
        QCOMPARE(out.pixelColor(0, 0).red(), 3);
        QVERIFY(!box.take(&out));
        const FrameMailbox::Stats s = box.stats();
        QCOMPARE(s.offered, quint64(3));
        QCOMPARE(s.delivered, quint64(1));
        QCOMPARE(s.dropped, quint64(2));
        QVERIFY(box.put(frameOf(4)));    // vacío otra vez: aviso
    }

    // 4 cámaras a 30 fps desde sus hilos y la interfaz bloqueada 5 s: la
    // memoria no crece con el buzón; con una señal encolada por frame, sí.
    void memoryStaysBoundedWhileTheInterfaceIsBlocked()
    {
        const auto run = [](bool mailbox) {
            std::vector<std::unique_ptr<FrameMailbox>> boxes;
            for (int i = 0; i < 4; ++i)
                boxes.push_back(std::make_unique<FrameMailbox>());
            QueuedForwarder forwarder;
            Sink sink;
            QObject::connect(&forwarder, &QueuedForwarder::frame, &sink, &Sink::onFrame, Qt::QueuedConnection);
            std::atomic<bool> stop{false};
            std::atomic<int> notices{0};
            std::vector<QThread*> producers;
            for (int cam = 0; cam < 4; ++cam) {
                producers.push_back(QThread::create([&, cam] {
                    QElapsedTimer t;
                    t.start();
                    int n = 0;
                    while (!stop) {
                        const int due = int(t.elapsed() * 30 / 1000);
                        for (; n < due; ++n) {
                            QImage f = frameOf(n);   // un frame nuevo, como el decodificador
                            if (mailbox) {
                                if (boxes[cam]->put(f))
                                    ++notices;
                            } else {
                                emit forwarder.frame(f);
                            }
                        }
                        QThread::msleep(2);
                    }
                }));
                producers.back()->start();
            }
            const double before = privateMB();
            QThread::msleep(5000);   // la interfaz no atiende eventos
            const double grown = privateMB() - before;
            stop = true;
            for (QThread* p : producers) {
                p->wait();
                delete p;
            }
            QCoreApplication::processEvents();
            QImage out;
            quint64 offered = 0, dropped = 0;
            for (auto& b : boxes) {
                b->take(&out);
                offered += b->stats().offered;
                dropped += b->stats().dropped;
            }
            return std::tuple<double, quint64, quint64, int>(grown, offered, dropped, sink.received);
        };
        const auto [boxGrowth, offered, dropped, unused] = run(true);
        Q_UNUSED(unused);
        const auto [queuedGrowth, unused2, unused3, received] = run(false);
        Q_UNUSED(unused2);
        Q_UNUSED(unused3);
        qInfo("interfaz bloqueada 5 s, 4×30 fps: con buzón +%.0f MB (%llu frames, %llu descartados); "
              "con una señal por frame +%.0f MB (%d frames encolados)",
              boxGrowth, offered, dropped, queuedGrowth, received);
        QVERIFY(offered >= 4 * 30 * 4);           // al menos 4 s de los 5 a 30 fps
        QVERIFY(dropped >= offered - 8);          // casi todo se descartó: nadie lo veía
#ifdef Q_OS_WIN
        QVERIFY2(boxGrowth < 30.0, qPrintable(QString::number(boxGrowth)));
        QVERIFY2(queuedGrowth > 200.0, qPrintable(QString::number(queuedGrowth)));   // el problema que se corrige
#endif
    }

    // Opcional: cuatro flujos reales por UDP con ffmpeg.
    void fourCamerasAt30Fps()
    {
        if (qEnvironmentVariable("BUHO_VIDEO_BENCH") != "1")
            QSKIP("Medición opcional: BUHO_VIDEO_BENCH=1 (necesita ffmpeg con libx264)");
        QString ffmpeg = qEnvironmentVariable("FRECCIA_FFMPEG_PATH");
        if (ffmpeg.isEmpty())
            ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (ffmpeg.isEmpty())
            QSKIP("No se encontró ffmpeg");

        // QtTest 6.7 agrega en JUnit mensajes de distintos hilos al mismo
        // contenedor. Serializar su escritura mientras funcionan los receptores.
        static QMutex logMutex;
        static QtMessageHandler testLogger = nullptr;
        {
            const QMutexLocker lock(&logMutex);
            testLogger = qInstallMessageHandler([](QtMsgType type, const QMessageLogContext& context,
                                                   const QString& message) {
                const QMutexLocker lock(&logMutex);
                testLogger(type, context, message);
            });
        }
        const auto restoreLogger = qScopeGuard([] {
            const QMutexLocker lock(&logMutex);
            qInstallMessageHandler(testLogger);
        });

        VideoSubsystem video;
        video.setFfmpegPath(ffmpeg);
        QList<quint16> ports;
        for (int i = 0; i < 4; ++i)
            ports << freeUdpPort();
        int shown[5] = {0, 0, 0, 0, 0};
        connect(&video, &VideoSubsystem::frameReady, this, [&shown](int cam, const QImage&) { ++shown[cam]; });
        for (int i = 0; i < 4; ++i)
            video.start(i + 1, ports[i]);

        std::vector<std::unique_ptr<QProcess>> senders;
        for (quint16 port : ports) {
            auto p = std::make_unique<QProcess>();
            p->setProcessChannelMode(QProcess::ForwardedErrorChannel);
            p->start(ffmpeg, {"-hide_banner", "-nostdin", "-loglevel", "error", "-re", "-f", "lavfi", "-i",
                              "testsrc=size=640x360:rate=30", "-c:v", "libx264", "-preset", "ultrafast",
                              "-tune", "zerolatency", "-g", "30", "-t", "50", "-f", "mpegts",
                              QString("udp://127.0.0.1:%1?pkt_size=1316").arg(port)});
            QVERIFY(p->waitForStarted(5000));
            senders.push_back(std::move(p));
        }
        QTRY_VERIFY_WITH_TIMEOUT(shown[1] && shown[2] && shown[3] && shown[4], 15000);
        QTest::qWait(1000);   // vaciar las imágenes acumuladas al arrancar
        quint64 offered0[5], dropped0[5];
        int shown0[5];
        for (int c = 1; c <= 4; ++c) {
            offered0[c] = video.stats(c).offered;
            dropped0[c] = video.stats(c).dropped;
            shown0[c] = shown[c];
        }
        QElapsedTimer freeElapsed;
        freeElapsed.start();
        QTest::qWait(20000);   // interfaz libre
        const double freeSeconds = freeElapsed.elapsed() / 1000.0;
        QString free;
        double shownFps[5] = {};
        quint64 droppedAtBlock[5] = {};
        for (int c = 1; c <= 4; ++c) {
            const auto stats = video.stats(c);
            shownFps[c] = (shown[c] - shown0[c]) / freeSeconds;
            droppedAtBlock[c] = stats.dropped;
            free += QString(" c%1 %2 fps recibidos / %3 mostrados / %4 descartados;")
                        .arg(c)
                        .arg((stats.offered - offered0[c]) / freeSeconds, 0, 'f', 1)
                        .arg(shownFps[c], 0, 'f', 1)
                        .arg(stats.dropped - dropped0[c]);
        }
        const double before = privateMB();
        QThread::msleep(5000);   // interfaz bloqueada
        const double grown = privateMB() - before;
        quint64 droppedDuringBlock[5] = {};
        for (int c = 1; c <= 4; ++c)
            droppedDuringBlock[c] = video.stats(c).dropped - droppedAtBlock[c];
        QTest::qWait(1000);
        qInfo("4 cámaras, 20 s con la interfaz libre:%s interfaz bloqueada 5 s: +%.0f MB",
              qPrintable(free), grown);
        for (auto& p : senders) {
            p->kill();
            p->waitForFinished(3000);
        }
        video.stopAll();
        for (int c = 1; c <= 4; ++c) {
            QVERIFY2(shownFps[c] >= 24.0, qPrintable(QString("Cámara %1: %2 fps entregados").arg(c).arg(shownFps[c])));
            QVERIFY2(droppedDuringBlock[c] > 0, "una cámara dejó de producir durante el bloqueo");
        }
        if (before >= 0)
            QVERIFY2(grown < 30.0, qPrintable(QString("Memoria privada durante el bloqueo: +%1 MiB").arg(grown)));
    }
};

QTEST_MAIN(TestVideoMailbox)
#include "tst_video_mailbox.moc"
