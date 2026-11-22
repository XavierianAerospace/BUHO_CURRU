// Tiempo de cuadro de la ventana 2D con el simulador a 50 Hz (Etapa 2, criterio
// «GUI p95 < 16 ms»). OPCIONAL: solo con BUHO_GUI_BENCH=1.
//
// Aproximación offscreen, sin sesión de escritorio: la adquisición corre en su
// hilo con el doble de SerialReader alimentado a 50 Hz; cada 16 ms se redibuja la
// ventana COMPLETA con grab() (cota superior: la interfaz real solo repinta lo que
// cambia) y se mide el retraso del bucle de eventos. Render por software, sin GPU
// ni sincronización vertical: no sustituye a la medición en el equipo real.
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "SensorManager.h"
#include "WindowManager.h"
#include "widget.h"

#include <QElapsedTimer>
#include <QThread>
#include <QTimer>
#include <QtTest>

#include <algorithm>
#include <atomic>
#include <vector>

using namespace buho_test;

namespace {

double percentile(std::vector<double> v, double p)
{
    if (v.empty())
        return 0;
    std::sort(v.begin(), v.end());
    const size_t i = std::min(v.size() - 1, size_t(p * double(v.size() - 1) + 0.5));
    return v[i];
}

} // namespace

class TestGuiFrameTime : public QObject
{
    Q_OBJECT

private slots:
    void dashboardFrameTimeAt50Hz()
    {
        if (qEnvironmentVariable("BUHO_GUI_BENCH") != "1")
            QSKIP("Medición opcional: BUHO_GUI_BENCH=1");
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        manager.start();
        Widget dashboard(&windows);
        dashboard.resize(1280, 720);
        dashboard.show();
        QTest::qWait(200);

        const QPointer<SerialReader> reader = lastSerialReader();
        QVERIFY(reader);
        std::atomic<bool> stop{false};
        QThread* producer = QThread::create([&] {   // simulador a 50 Hz
            const QByteArray line = frame17() + "\r\n";
            QElapsedTimer t;
            t.start();
            int sent = 0;
            while (!stop) {
                const int due = int(t.elapsed() / 20) + 1;
                for (; sent < due; ++sent)
                    emit reader->dataReceived(line);
                QThread::msleep(1);
            }
        });
        producer->start();

        std::vector<double> frames;   // ms por redibujado completo
        std::vector<double> lag;      // ms de retraso del bucle de eventos
        QElapsedTimer clock;
        clock.start();
        qint64 expected = 16;
        QTimer tick;
        tick.setTimerType(Qt::PreciseTimer);
        QObject::connect(&tick, &QTimer::timeout, &dashboard, [&] {
            lag.push_back(double(std::max<qint64>(0, clock.elapsed() - expected)));
            expected = clock.elapsed() + 16;
            QElapsedTimer f;
            f.start();
            dashboard.grab();
            frames.push_back(f.nsecsElapsed() / 1e6);
        });
        tick.start(16);
        QTest::qWait(10000);
        tick.stop();
        stop = true;
        producer->wait();
        delete producer;
        manager.shutdown();

        QVERIFY(frames.size() > 100);
        qInfo("cuadros: %d; redibujado completo p50 %.1f ms, p95 %.1f ms, p99 %.1f ms; "
              "retraso del bucle de eventos p95 %.1f ms",
              int(frames.size()), percentile(frames, 0.5), percentile(frames, 0.95),
              percentile(frames, 0.99), percentile(lag, 0.95));
    }
};

QTEST_MAIN(TestGuiFrameTime)
#include "tst_gui_frametime.moc"
