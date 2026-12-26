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
#include "ChartPanel.h"
#include "widget.h"

#include <QElapsedTimer>
#include <QThread>
#include <QSlider>
#include <QTimer>
#include <QtCharts/QLineSeries>
#include <QtTest>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#endif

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

// Memoria privada del proceso en MB (-1 si no se puede leer).
double privateMB()
{
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS_EX pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc)))
        return double(pmc.PrivateUsage) / (1024.0 * 1024.0);
#endif
    return -1;
}

// Tiempo de CPU del proceso (todos los hilos), en segundos (-1 si no se puede).
double cpuSeconds()
{
#ifdef Q_OS_WIN
    FILETIME created, exited, kernel, user;
    if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) {
        const auto toS = [](const FILETIME& f) {
            return double((quint64(f.dwHighDateTime) << 32) | f.dwLowDateTime) / 1e7;
        };
        return toS(kernel) + toS(user);
    }
#endif
    return -1;
}

// Muestra sintética a 50 Hz con valores que cambian (senoides y ruido
// determinista), para que las gráficas dibujen líneas reales.
SensorData syntheticSample(qint64 i)
{
    SensorData d = sample(int(i % 1000000));
    const double s = double(i) / 50.0;
    const double noise = double((i * 7919) % 101) / 100.0 - 0.5;
    d.Roll = float(20.0 * std::sin(s / 3.0) + noise);
    d.Pitch = float(10.0 * std::sin(s / 5.0) + noise);
    d.Yaw = float(std::fmod(s * 3.0, 360.0) - 180.0);
    d.latitude = 4.62834567 + 1e-4 * std::sin(s / 60.0);
    d.longitude = -74.06412345 + 1e-4 * std::cos(s / 60.0);
    d.AltDiff = float(100.0 * std::sin(s / 120.0) + noise);
    d.pressure = float(752.0 + 5.0 * std::sin(s / 90.0) + noise);
    d.temperature = float(18.0 + 2.0 * std::sin(s / 200.0) + noise);
    d.hdop = float(0.9 + 0.1 * noise);
    d.seq = uint64_t(i + 1);
    d.rxMonoNs = i * 20000000;   // 50 Hz
    d.rxUtcMs = 1795000000000 + i * 20;
    return d;
}

} // namespace

class TestGuiFrameTime : public QObject
{
    Q_OBJECT

private slots:
    // Un título que no cabe lo recorta Qt Charts letra por letra, con un documento de
    // texto en cada intento y en cada cambio de eje: con la franja de avisos a la
    // vista, las 10 gráficas paraban la interfaz varios segundos (medido el 2026-12-26).
    void axisTitlesAlwaysFit_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<int>("height");
        for (int height : {120, 135, 150, 170, 200, 260, 400})
            for (int width : {150, 260, 420})
                QTest::newRow(qPrintable(QString("%1x%2").arg(width).arg(height))) << width << height;
    }
    void axisTitlesAlwaysFit()
    {
        QFETCH(int, width);
        QFETCH(int, height);
        const bool measure = qEnvironmentVariable("BUHO_GUI_BENCH") == "1";
        double worst = 0;
        for (const ChartSpec& spec : DashboardViewModel::charts()) {
            ChartPanel panel(spec, Theme::Mode::Dark);
            panel.setAttribute(Qt::WA_DontShowOnScreen);
            panel.resize(500, 420);
            panel.show();
            DashboardViewModel::ChartUpdate u;
            u.text = QStringLiteral("Dato");
            const auto feed = [&](int i) {
                u.t = i * 0.2;
                u.value = 1000 * std::sin(i / 9.0) * i;
                panel.addPoint(u, 60);
                panel.refresh();
                QCoreApplication::processEvents();
            };
            for (int i = 0; i < 10; ++i)
                feed(i);
            panel.resize(width, height);   // aparece la franja: menos sitio
            QCoreApplication::processEvents();
            QCoreApplication::processEvents();
            const QRectF plot = panel.chart()->plotArea();
            for (QAbstractAxis* axis : panel.chart()->axes()) {
                const double room = axis->orientation() == Qt::Vertical ? plot.height() : plot.width();
                const double title = axis->isTitleVisible() ? QFontMetricsF(axis->titleFont()).horizontalAdvance(axis->titleText()) : 0;
                QVERIFY2(title <= room || measure, qPrintable(QString("%1: «%2» mide %3 y hay %4").arg(spec.name, axis->titleText()).arg(title).arg(room)));
                // Nunca a medias: el título completo, la unidad o nada.
                const QString unit = axis->orientation() == Qt::Vertical ? spec.unit : QStringLiteral("s");
                QVERIFY2(!axis->isTitleVisible() || axis->titleText() == panel.axisTitle(axis->orientation())
                             || axis->titleText() == unit,
                         qPrintable(QString("%1: título a medias «%2»").arg(spec.name, axis->titleText())));
            }
            QElapsedTimer clock;
            clock.start();
            for (int i = 10; i < (measure ? 60 : 12); ++i)
                feed(i);
            worst = std::max(worst, clock.nsecsElapsed() / 1e6 / 50);
        }
        if (measure)
            qInfo("%d x %d: %.2f ms por refresco en la gráfica más lenta", width, height, worst);
    }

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

    // REN-02: el coste no debe crecer con la duración de la sesión. Se llena la
    // ventana 2D con datos sintéticos a 50 Hz tan rápido como los procesa (no
    // en tiempo real) y, al llegar a 1, 10, 30, 60 y 120 minutos de datos, se
    // mide: lo que tarda en procesar 1 s de telemetría (50 muestras), el
    // redibujado completo y la memoria privada. Ventana «Máx» (la de arranque)
    // y 60 s. BUHO_BENCH_BUDGET_S (por defecto 900) corta la medición si tarda
    // demasiado e informa hasta dónde llegó.
    void dashboardCostVsSessionLength_data()
    {
        QTest::addColumn<int>("slider");
        QTest::newRow("Max") << 7;
        QTest::newRow("60 s") << 6;
    }
    void dashboardCostVsSessionLength()
    {
        if (qEnvironmentVariable("BUHO_GUI_BENCH") != "1")
            QSKIP("Medición opcional: BUHO_GUI_BENCH=1");
        QFETCH(int, slider);
        const int budgetS = qEnvironmentVariableIsSet("BUHO_BENCH_BUDGET_S")
                                ? qEnvironmentVariableIntValue("BUHO_BENCH_BUDGET_S") : 900;
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        Widget dashboard(&windows);
        dashboard.resize(1280, 720);
        dashboard.show();
        dashboard.findChild<QSlider*>()->setValue(slider);
        QTest::qWait(200);
        const double baseMB = privateMB();

        QElapsedTimer wall;
        wall.start();
        qint64 i = 0;
        for (int minutes : {1, 10, 30, 60, 120}) {
            const qint64 target = qint64(minutes) * 60 * 50;
            while (i < target) {   // avance rápido, en lotes de 5 s
                for (int k = 0; k < 250 && i < target; ++k)
                    bus.publish(syntheticSample(i++));
                QCoreApplication::processEvents();
                if (wall.elapsed() > qint64(budgetS) * 1000) {
                    qInfo("corte por tiempo: %.1f min de datos en %d s; memoria privada +%.0f MB",
                          double(i) / 3000.0, budgetS, privateMB() - baseMB);
                    return;
                }
            }
            std::vector<double> ingest, frames;
            for (int r = 0; r < 20; ++r) {   // 1 s de telemetría, 20 veces
                QElapsedTimer f;
                f.start();
                for (int k = 0; k < 50; ++k)
                    bus.publish(syntheticSample(i++));
                QCoreApplication::processEvents();
                ingest.push_back(f.nsecsElapsed() / 1e6);
            }
            QTest::qWait(120);   // refresco pendiente, si lo hay
            std::vector<double> refresh;   // un refresco con las 10 gráficas cambiadas
            for (int r = 0; r < 20; ++r) {
                bus.publish(syntheticSample(i++));
                QCoreApplication::processEvents();
                dashboard.refreshNow();   // por si el refresco quedó para el temporizador
                bus.publish(syntheticSample(i++));
                QCoreApplication::sendPostedEvents();
                QElapsedTimer f;
                f.start();
                dashboard.refreshNow();
                refresh.push_back(f.nsecsElapsed() / 1e6);
            }
            for (int r = 0; r < 10; ++r) {
                QElapsedTimer f;
                f.start();
                dashboard.grab();
                frames.push_back(f.nsecsElapsed() / 1e6);
            }
            qInfo("%3d min (%7lld muestras): 1 s de datos p50 %.1f ms, p95 %.1f ms; refresco p50 %.2f ms, "
                  "p95 %.2f ms; redibujado p50 %.1f ms, "
                  "p95 %.1f ms; memoria privada +%.0f MB; puntos en la serie de Roll %d; %.0f s",
                  minutes, i, percentile(ingest, 0.5), percentile(ingest, 0.95), percentile(refresh, 0.5),
                  percentile(refresh, 0.95), percentile(frames, 0.5),
                  percentile(frames, 0.95), privateMB() - baseMB, int(dashboard.panels().first()->series()->count()),
                  wall.elapsed() / 1000.0);
        }
    }

    // Latencia de extremo a extremo (Documento 9 §7): desde que el puerto serie
    // entrega la línea hasta que la gráfica la contiene al redibujar. El índice
    // de cada trama va codificado en la temperatura (0,00…49,95 °C, sin repetir
    // en 20 s). Simulador a 50 Hz, 10 s, redibujado cada 16 ms.
    void endToEndLatencyAt50Hz()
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
        ChartPanel* temperature = nullptr;
        for (ChartPanel* p : dashboard.panels())
            if (p->spec().field == SensorField::Temperature)
                temperature = p;
        QVERIFY(temperature);

        const QPointer<SerialReader> reader = lastSerialReader();
        QVERIFY(reader);
        QElapsedTimer clock;
        clock.start();
        std::vector<std::atomic<qint64>> sentAt(1000);
        for (auto& s : sentAt)
            s = -1;
        std::atomic<bool> stop{false};
        const QByteArray line = frame17();
        const QByteArray head = line.left(line.lastIndexOf(',') + 1);
        QThread* producer = QThread::create([&] {
            int sent = 0;
            while (!stop) {
                const int due = int(clock.elapsed() / 20) + 1;
                for (; sent < due; ++sent) {
                    const int code = sent % 1000;
                    sentAt[code] = clock.nsecsElapsed();
                    emit reader->dataReceived(head + QByteArray::number(code / 20.0, 'f', 2) + "\r\n");
                }
                QThread::msleep(1);
            }
        });
        producer->start();

        std::vector<double> latency, arrival;
        // Llegada al hilo de la interfaz (como la ventana: conexión encolada).
        QObject::connect(&bus, &TelemetryBus::samplePublished, &dashboard, [&](const SensorData& d) {
            const int code = int(std::lround(double(d.temperature) * 20.0));
            if (code >= 0 && code < 1000 && sentAt[code] >= 0)
                arrival.push_back((clock.nsecsElapsed() - sentAt[code]) / 1e6);
        }, Qt::QueuedConnection);
        QTimer tick;
        tick.setTimerType(Qt::PreciseTimer);
        QObject::connect(&tick, &QTimer::timeout, &dashboard, [&] {
            dashboard.grab();
            const QLineSeries* s = temperature->series();
            if (s->count() == 0)
                return;
            const int code = int(std::lround(s->at(s->count() - 1).y() * 20.0));
            if (code < 0 || code >= 1000 || sentAt[code] < 0)
                return;
            latency.push_back((clock.nsecsElapsed() - sentAt[code]) / 1e6);
        });
        QTest::qWait(1000);   // arranque
        tick.start(16);
        QTest::qWait(10000);
        tick.stop();
        stop = true;
        producer->wait();
        delete producer;
        manager.shutdown();
        QVERIFY(latency.size() > 100);
        qInfo("latencia serie -> gráfica dibujada: p50 %.1f ms, p95 %.1f ms, máx %.1f ms (%d cuadros); "
              "serie -> hilo de la interfaz: p50 %.1f ms, p95 %.1f ms",
              percentile(latency, 0.5), percentile(latency, 0.95), percentile(latency, 1.0), int(latency.size()),
              percentile(arrival, 0.5), percentile(arrival, 0.95));
    }

    // Soak (Documento 9 §7, REN-02): la adquisición real en su hilo con el
    // doble del puerto serie a 50 Hz, en tiempo real, durante
    // BUHO_SOAK_MINUTES (opcional; 120 para el criterio). Cada minuto: memoria
    // privada, redibujado completo (p95 de los del minuto, uno por segundo) y
    // retraso del bucle de eventos (p95). Tras detener el productor se vacía
    // la cola y se verifica que todas las muestras llegaron a la gráfica.
    void soakAt50Hz()
    {
        const int minutes = qEnvironmentVariableIntValue("BUHO_SOAK_MINUTES");
        if (minutes <= 0)
            QSKIP("Medición opcional: BUHO_SOAK_MINUTES=<minutos>");
        Workspace ws;
        QVERIFY(ws.isValid());
        serialOpenSucceeds() = true;   // enlace abierto, sin ciclo de reconexión
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        manager.start();
        Widget dashboard(&windows);
        dashboard.resize(1280, 720);
        dashboard.show();
        QTest::qWait(500);

        const QPointer<SerialReader> reader = lastSerialReader();
        QVERIFY(reader);
        std::atomic<bool> stop{false};
        std::atomic<qint64> sent{0};
        QThread* producer = QThread::create([&] {
            QElapsedTimer clock;
            clock.start();
            qint64 n = 0;
            while (!stop) {
                const qint64 due = clock.elapsed() / 20 + 1;
                for (; n < due; ++n) {
                    QByteArray line = frame17();
                    const double s = double(n) / 50.0;
                    line.replace("1.50,-2.25", QByteArray::number(20.0 * std::sin(s / 3.0), 'f', 2) + ",-2.25");
                    emit reader->dataReceived(line + "\r\n");
                }
                sent = n;
                QThread::msleep(2);
            }
        });
        producer->start();

        const double baseMB = privateMB();
        std::vector<double> frames, lag;
        QElapsedTimer clock;
        clock.start();
        qint64 expected = 100;
        QTimer tick;
        tick.setTimerType(Qt::PreciseTimer);
        QObject::connect(&tick, &QTimer::timeout, &dashboard, [&] {
            lag.push_back(double(std::max<qint64>(0, clock.elapsed() - expected)));
            expected = clock.elapsed() + 100;
        });
        tick.start(100);
        for (int m = 1; m <= minutes; ++m) {
            frames.clear();
            lag.clear();
            const double cpu0 = cpuSeconds();
            for (int s = 0; s < 60; ++s) {
                QTest::qWait(1000);
                QElapsedTimer f;
                f.start();
                dashboard.grab();
                frames.push_back(f.nsecsElapsed() / 1e6);
            }
            const qint64 graphed = qint64(dashboard.panels().first()->buffer().appended());
            qInfo("soak %3d min: CPU del proceso %.1f %% de un núcleo; memoria privada +%.1f MB; "
                  "redibujado p50 %.1f ms, p95 %.1f ms; "
                  "retraso del bucle p95 %.1f ms, máx %.1f ms; enviadas %lld, graficadas %lld",
                  m, (cpuSeconds() - cpu0) / 60.0 * 100.0, privateMB() - baseMB, percentile(frames, 0.5),
                  percentile(frames, 0.95),
                  percentile(lag, 0.95), percentile(lag, 1.0), qint64(sent), graphed);
        }
        tick.stop();
        stop = true;
        producer->wait();
        delete producer;
        const qint64 sentTotal = sent.load();
        QTRY_COMPARE_WITH_TIMEOUT(qint64(dashboard.panels().first()->buffer().appended()), sentTotal, 5000);
        qInfo("tras vaciar la cola: %lld muestras enviadas y graficadas", sentTotal);
        manager.shutdown();
    }
};

QTEST_MAIN(TestGuiFrameTime)
#include "tst_gui_frametime.moc"
