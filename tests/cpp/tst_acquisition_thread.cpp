// SensorManager con su hilo de adquisición — Etapa 2 (ARQ-01, REN-01, COM-05).
//
// En las Etapas 0 y 1 toda la cadena serie -> parser -> calidad -> disco ->
// publicación corría en el hilo de la interfaz: un repintado pesado o un diálogo
// modal retrasaba la lectura y las marcas de tiempo de recepción. Ahora corre en
// un hilo propio y la fachada SensorManager conserva la API de la interfaz.
//
// El puerto serie se simula con el doble de SerialReader: un hilo "productor"
// emite sus líneas como lo haría readyRead.
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "SensorManager.h"
#include "infrastructure/storage/SessionWriter.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QElapsedTimer>
#include <QPointer>
#include <QSemaphore>
#include <QSignalSpy>
#include <QThread>
#include <QTimer>
#include <QtTest>

#include <atomic>

using namespace buho_test;

namespace {

// Bloquea el hilo actual sin procesar eventos, como un repintado pesado o un
// diálogo que congela la interfaz.
void stallCurrentThread(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
    }
}

// Entrega `total` líneas desde un hilo aparte: una cada `periodMs` (en trozos,
// como readyRead) o, con periodMs = 0, todas de golpe.
QThread* startProducer(SerialReader* reader, int total, int periodMs)
{
    QThread* producer = QThread::create([reader, total, periodMs] {
        const QByteArray line = frame17() + "\r\n";
        QElapsedTimer t;
        t.start();
        int sent = 0;
        while (sent < total) {
            const int due = periodMs > 0 ? qMin(total, int(t.elapsed() / periodMs) + 1) : total;
            for (; sent < due; ++sent)
                emit reader->dataReceived(line);
            if (sent < total)
                QThread::msleep(1);
        }
    });
    producer->start();
    return producer;
}

bool finishProducer(QThread* producer)
{
    // Se espera procesando eventos: el hilo de la prueba hace de hilo de interfaz.
    const bool finished = QTest::qWaitFor([producer] { return producer->isFinished(); }, 15000);
    producer->wait();
    delete producer;
    return finished;
}

qint64 maxGapMs(const std::vector<SensorData>& samples)
{
    qint64 gap = 0;
    for (size_t i = 1; i < samples.size(); ++i)
        gap = qMax(gap, (samples[i].rxMonoNs - samples[i - 1].rxMonoNs) / 1000000);
    return gap;
}

// «Interfaz» de prueba: cada muestra le cuesta `workUs` (como dibujar las
// gráficas). Un hilo aparte le envía cada 5 ms un evento, como haría un clic del
// usuario, y se mide cuánto espera hasta atenderse: con una cola de miles de
// muestras delante, espera a que se procesen todas (la interfaz «congelada»).
class SlowInterface
{
public:
    SlowInterface(TelemetryBus* bus, int workUs) : m_workUs(workUs)
    {
        QObject::connect(bus, &TelemetryBus::samplePublished, &m_context, [this](const SensorData&) {
            ++received;
            QElapsedTimer t;
            t.start();
            while (t.nsecsElapsed() < m_workUs * 1000LL) {
            }
        });
        m_clock.start();
        m_probe = QThread::create([this] {
            while (!m_stop) {
                const qint64 sent = m_clock.nsecsElapsed();
                QMetaObject::invokeMethod(&m_context, [this, sent] {
                    maxLatencyMs = qMax(maxLatencyMs, (m_clock.nsecsElapsed() - sent) / 1000000);
                }, Qt::QueuedConnection);
                QThread::msleep(5);
            }
        });
        m_probe->start();
    }
    ~SlowInterface()
    {
        m_stop = true;
        m_probe->wait();
        delete m_probe;
    }
    // Atiende los eventos de sondeo pendientes.
    void settle() { QTest::qWait(50); }

    qint64 received = 0;
    qint64 maxLatencyMs = 0;

private:
    int m_workUs;
    QObject m_context;
    QElapsedTimer m_clock;
    QThread* m_probe = nullptr;
    std::atomic<bool> m_stop{false};
};

// Una hora de datos a 10 Hz en formato samples-v1 (36.000 filas).
QString writeOneHour(const Workspace& ws)
{
    SessionWriter w;
    if (!w.openRecording(QDateTime::fromString("2026-11-21T15:30:12.345Z", Qt::ISODateWithMs)))
        return QString();
    for (int i = 0; i < 36000; ++i) {
        SensorData d = sample(i);
        d.rxMonoNs = int64_t(i) * 100000000;
        d.rxUtcMs = 1795000000000 + int64_t(i) * 100;
        w.writeSample(d);
    }
    w.close();
    Q_UNUSED(ws);
    return w.samplesPath();
}

bool consecutiveFromOne(const std::vector<SensorData>& samples)
{
    for (size_t i = 0; i < samples.size(); ++i)
        if (samples[i].seq != uint64_t(i + 1))
            return false;
    return true;
}

} // namespace

class TestAcquisitionThread : public QObject
{
    Q_OBJECT

private slots:
    void init() { resetProbes(); }

    void diagnosticsReturnsWithoutWaitingForTheWorker()
    {
        Workspace ws;
        TelemetryBus bus;
        SensorManager manager(&bus);
        manager.start();
        const auto reader = lastSerialReader();
        QVERIFY(reader);
        QSemaphore inWorker;
        QSemaphore releaseWorker;
        QMetaObject::invokeMethod(reader.data(), [&] {
            inWorker.release();
            releaseWorker.tryAcquire(1, 2000);
        }, Qt::QueuedConnection);
        const bool reached = inWorker.tryAcquire(1, 3000);
        QSignalSpy ready(&manager, &SensorManager::diagnosticsReady);
        QElapsedTimer elapsed;
        elapsed.start();
        for (int i = 0; i < 20; ++i)
            manager.requestDiagnostics();
        const qint64 requestMs = elapsed.elapsed();
        releaseWorker.release();
        manager.acceptedLines();  // barrera: el trabajador ya salió de la espera
        QVERIFY(reached);
        QVERIFY2(requestMs < 300, qPrintable(QString("%1 ms").arg(requestMs)));
        QTRY_COMPARE(ready.count(), 1);
        QCOMPARE(ready.first().first().toULongLong(), quint64(0));
    }

    void samplesArePublishedFromTheAcquisitionThread()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        QCOMPARE(manager.acquisitionThread(), QThread::currentThread());   // aún sin hilo
        manager.start();
        QVERIFY(manager.isThreaded());
        QThread* acquisition = manager.acquisitionThread();
        QVERIFY(acquisition && acquisition != QThread::currentThread());
        QCOMPARE(acquisition->objectName(), QString("adquisicion"));

        std::atomic<QThread*> emitter{nullptr};
        QObject::connect(&bus, &TelemetryBus::samplePublished, &bus,
                         [&emitter](const SensorData&) { emitter = QThread::currentThread(); },
                         Qt::DirectConnection);
        manager.processRawData(frame17() + "\n");   // se ejecuta en el hilo de adquisición
        QCOMPARE(emitter.load(), acquisition);
        QTRY_COMPARE(published.samples.size(), size_t(1));   // llega encolada a este hilo
        manager.shutdown();
    }

    // Criterio de la Etapa 2: un bloqueo de la interfaz de 500 ms ya no retrasa la
    // adquisición. 2 s de datos a 200 Hz: ninguna muestra perdida ni reordenada y
    // las marcas de recepción siguen el ritmo del puerto.
    void guiStallDoesNotDelayAcquisition()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        manager.start();
        const QPointer<SerialReader> reader = lastSerialReader();
        QVERIFY(reader);

        const int total = 400;
        QThread* producer = startProducer(reader, total, 5);
        QTest::qWait(500);
        stallCurrentThread(500);
        QVERIFY(finishProducer(producer));
        QTRY_COMPARE_WITH_TIMEOUT(published.samples.size(), size_t(total), 10000);
        manager.shutdown();

        QVERIFY(consecutiveFromOne(published.samples));
        const qint64 gap = maxGapMs(published.samples);
        qInfo("hueco máximo entre marcas de recepción: %d ms (con la interfaz bloqueada 500 ms)", int(gap));
        QVERIFY2(gap < 150, qPrintable(QString("hueco de %1 ms").arg(gap)));
        QCOMPARE(ws.sessions().size(), 1);
        QCOMPARE(readLines(ws.sessions().first().absoluteFilePath() + "/samples.csv").size(), total + 1);
    }

    // Control de la prueba anterior: el mismo escenario sin hilo (como en las
    // Etapas 0 y 1) sí retrasa la adquisición mientras la interfaz está bloqueada.
    // Demuestra que la prueba anterior distingue ambos diseños.
    void guiStallDelaysAcquisitionWithoutThread_control()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);   // sin start(): todo en el hilo de la prueba
        const QPointer<SerialReader> reader = lastSerialReader();
        QVERIFY(reader);

        const int total = 400;
        QThread* producer = startProducer(reader, total, 5);
        QTest::qWait(500);
        stallCurrentThread(500);
        QVERIFY(finishProducer(producer));
        QTRY_COMPARE_WITH_TIMEOUT(published.samples.size(), size_t(total), 10000);
        manager.shutdown();

        QVERIFY(consecutiveFromOne(published.samples));   // tampoco se pierde nada...
        const qint64 gap = maxGapMs(published.samples);
        qInfo("sin hilo: hueco máximo de %d ms", int(gap));
        QVERIFY2(gap >= 400, qPrintable(QString("hueco de %1 ms").arg(gap)));   // ...pero llega tarde
    }

    // Ráfaga muy por encima de 200 Hz: todo llega, en orden, al bus y al disco.
    void burstOfLinesIsNotLost()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        manager.start();
        const QPointer<SerialReader> reader = lastSerialReader();
        QVERIFY(reader);

        const int total = 5000;
        QVERIFY(finishProducer(startProducer(reader, total, 0)));
        QTRY_COMPARE_WITH_TIMEOUT(published.samples.size(), size_t(total), 20000);
        QCOMPARE(manager.acceptedLines(), quint64(total));
        manager.shutdown();
        QVERIFY(consecutiveFromOne(published.samples));
        QCOMPARE(readLines(ws.sessions().first().absoluteFilePath() + "/samples.csv").size(), total + 1);
    }

    // "Reiniciar" con muestras aún en cola: el aviso llega a la interfaz después
    // de todas ellas, así las vistas no se rellenan con datos de la sesión cerrada.
    void resetArrivesAfterPendingSamples()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        manager.start();
        const QPointer<SerialReader> reader = lastSerialReader();
        QVERIFY(reader);

        QStringList events;
        size_t publishedAtReset = 0;
        QObject::connect(&manager, &SensorManager::sampleProcessed, &manager,
                         [&events](const SensorData&) { events << "s"; });
        QObject::connect(&manager, &SensorManager::sessionCleared, &manager, [&] {
            events << "R";
            publishedAtReset = published.samples.size();
        });

        for (int i = 0; i < 50; ++i)
            emit reader->dataReceived(frame17() + "\n");   // en cola del hilo de adquisición
        manager.clearData();                                // se ejecuta después de las 50
        QCOMPARE(manager.getVectorData().size(), size_t(0));

        QTRY_COMPARE(events.size(), 51);
        QCOMPARE(events.count("s"), 50);
        QCOMPARE(events.last(), QString("R"));
        QCOMPARE(publishedAtReset, size_t(50));
        manager.shutdown();
        QCOMPARE(ws.sessions().size(), 1);
        QCOMPARE(readLines(ws.sessions().first().absoluteFilePath() + "/samples.csv").size(), 51);
    }

    // Las órdenes de la interfaz se ejecutan en el hilo de adquisición y su
    // resultado se ve en cuanto vuelven; el estado del enlace se refleja en la fachada.
    void guiCommandsAndLinkStateWorkAcrossThreads()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        serialOpenSucceeds() = true;
        TelemetryBus bus;
        SensorManager manager(&bus);
        manager.start();
        QTRY_COMPARE(manager.linkState(), int(SensorManager::Open));

        QVERIFY(manager.setSerial("COM7", 57600));
        QCOMPARE(manager.currentPort(), QString("COM7"));   // sin esperar a la señal
        QCOMPARE(manager.currentBaud(), 57600);

        manager.setReceivingEnabled(false);
        QCOMPARE(manager.isReceivingEnabled(), false);
        QSignalSpy replayDone(&manager, &SensorManager::replayFinished);
        QVERIFY(manager.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        QVERIFY(manager.isReplaying());
        QVERIFY(replayDone.wait(10000));   // asíncrona y con control de flujo (REN-06)
        QCOMPARE(manager.getVectorData().size(), size_t(1888));
        manager.endReplay();
        QVERIFY(!manager.isReplaying());
        QCOMPARE(manager.isReceivingEnabled(), false);   // estaba desactivada antes
        QVERIFY(!manager.loadFromCsv("no-existe-buho.csv"));
        QVERIFY(!manager.lastError().isEmpty());

        // COM-05 con el hilo en marcha: USB desconectado y reconectado.
        QSignalSpy link(&manager, &SensorManager::linkStateChanged);
        serialOpenSucceeds() = false;
        emit lastSerialReader()->linkError("dispositivo desconectado", true);
        QTRY_COMPARE(manager.linkState(), int(SensorManager::Reconnecting));
        serialOpenSucceeds() = true;
        QTRY_COMPARE_WITH_TIMEOUT(manager.linkState(), int(SensorManager::Open), 4000);
        QVERIFY(link.size() >= 3);   // Reconnecting, Opening, Open
        manager.shutdown();
    }

    // Cierre: el hilo termina, la sesión queda completa y la fachada deja de
    // usar el trabajador (sin bloqueos ni accesos a memoria liberada).
    void shutdownJoinsTheThreadAndClosesTheSession()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        manager.start();
        const QPointer<QThread> thread = manager.acquisitionThread();
        for (int i = 0; i < 3; ++i)
            manager.processRawData(frame17() + "\n");
        manager.shutdown();

        QVERIFY(thread);
        QVERIFY(thread->isFinished());
        QVERIFY(!manager.acquisitionThread());
        QCOMPARE(ws.sessions().size(), 1);
        const QString dir = ws.sessions().first().absoluteFilePath();
        QCOMPARE(readLines(dir + "/samples.csv").size(), 4);
        QCOMPARE(readLines(dir + "/raw.log").size(), 4);

        manager.processRawData(frame17() + "\n");
        manager.clearData();
        QCOMPARE(manager.getVectorData().size(), size_t(0));
        manager.shutdown();   // idempotente
        QCOMPARE(readLines(dir + "/samples.csv").size(), 4);
        QCOMPARE(ws.sessions().size(), 1);
    }

    // Criterio de REN-06: reproducir 1 h de datos sin congelar la interfaz. La
    // «interfaz» gasta 100 µs por muestra; a «Máx», con control de flujo, un
    // evento suyo nunca espera más de 150 ms. Control: las mismas 36.000 muestras
    // publicadas de golpe, como hacía «Ver antiguos» antes: el evento espera a
    // que se procesen todas (unos 3,6 s).
    void oneHourReplayDoesNotFreezeTheInterface()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const QString file = writeOneHour(ws);
        QVERIFY(!file.isEmpty());
        {
            TelemetryBus bus;
            SensorManager manager(&bus);
            manager.start();
            SlowInterface ui(&bus, 100);
            QSignalSpy done(&manager, &SensorManager::replayFinished);
            QElapsedTimer t;
            t.start();
            QVERIFY(manager.loadFromCsv(file));
            QVERIFY(done.wait(60000));
            QTRY_COMPARE(ui.received, qint64(36000));
            ui.settle();
            qInfo("1 h de datos (36.000 filas) a «Máx» en %lld ms; mayor espera de un evento de la interfaz: %lld ms",
                  t.elapsed(), ui.maxLatencyMs);
            QVERIFY2(ui.maxLatencyMs < 150, qPrintable(QString::number(ui.maxLatencyMs)));
            manager.shutdown();
        }
        {
            // Control: todo de golpe desde el hilo de adquisición.
            TelemetryBus bus;
            SensorManager manager(&bus);
            manager.start();
            SlowInterface ui(&bus, 100);
            const TelemetryCsv::ReadResult rows = TelemetryCsv::readFile(file);
            QCOMPARE(int(rows.rows.size()), 36000);
            QMetaObject::invokeMethod(manager.acquisitionThread()->eventDispatcher(), [&bus, &rows] {
                for (const SensorData& s : rows.rows)
                    bus.publish(s);
            }, Qt::BlockingQueuedConnection);
            QTRY_COMPARE_WITH_TIMEOUT(ui.received, qint64(36000), 60000);
            ui.settle();
            qInfo("control (todo de golpe): mayor espera de un evento de la interfaz %lld ms", ui.maxLatencyMs);
            QVERIFY2(ui.maxLatencyMs >= 1000, qPrintable(QString::number(ui.maxLatencyMs)));
            manager.shutdown();
        }
    }
};

QTEST_GUILESS_MAIN(TestAcquisitionThread)
#include "tst_acquisition_thread.moc"
