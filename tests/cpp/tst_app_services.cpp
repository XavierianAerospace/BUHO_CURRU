// Servicios de la aplicación e interfaz offscreen — Etapa 2 (ARQ-02, REN-04).
//
// Se usan las clases reales de la aplicación (biblioteca buho_app) con el doble de
// SerialReader: no se abre ningún puerto serie. La plataforma Qt es "offscreen"
// (no aparecen ventanas en el escritorio).
//
// ARQ-02: la grabación REC y el cronómetro funcionaban solo con la ventana 2D
// abierta. Aquí se prueban sin ninguna ventana.
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "SensorManager.h"
#include "WindowManager.h"
#include "widget.h"
#include "core/session/SessionClock.h"

#include <QLabel>
#include <QSignalSpy>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtTest>

using namespace buho_test;

namespace {

bool hasLabel(const QWidget& root, const QString& text)
{
    const auto labels = root.findChildren<QLabel*>();
    for (const QLabel* l : labels)
        if (l->text() == text)
            return true;
    return false;
}

// El valor visible de cada gráfica es el nombre de su serie (leyenda): las
// etiquetas labelRoll... se crean sin padre y no se muestran (deuda de la vista).
bool hasSeriesNamed(const QWidget& root, const QString& name)
{
    const auto views = root.findChildren<QChartView*>();
    for (const QChartView* v : views)
        for (const QAbstractSeries* s : v->chart()->series())
            if (s->name() == name)
                return true;
    return false;
}

int pointsOf(const QWidget& root, const QString& seriesObjectName)
{
    const auto views = root.findChildren<QChartView*>();
    for (const QChartView* v : views)
        for (QAbstractSeries* s : v->chart()->series())
            if (s->objectName() == seriesObjectName)
                if (auto* line = qobject_cast<QLineSeries*>(s))
                    return int(line->count());
    return -1;
}

bool hasLabelStartingWith(const QWidget& root, const QString& prefix)
{
    const auto labels = root.findChildren<QLabel*>();
    for (const QLabel* l : labels)
        if (l->text().startsWith(prefix))
            return true;
    return false;
}

} // namespace

class TestAppServices : public QObject
{
    Q_OBJECT

private slots:
    void init() { resetProbes(); }

    void recordingWorksWithoutAnyWindow()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);

        windows.iniciarGrabacion();
        QVERIFY(windows.isRecording());
        for (int i = 0; i < 3; ++i)
            manager.processRawData(frame17() + "\n");
        const QString path = windows.archivoGrabacion();
        windows.detenerGrabacion();

        const QStringList rows = readLines(path);
        QCOMPARE(rows.size(), 4);
        QCOMPARE(column(rows, 1, "lat"), QString("4.62834567"));
        manager.shutdown();
    }

    void sessionClockRunsWithoutAnyWindow()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);

        QVERIFY(!windows.sessionClock()->isRunning());
        manager.processRawData(frame17() + "\n");
        QVERIFY(windows.sessionClock()->isRunning());
        QTRY_COMPARE_WITH_TIMEOUT(windows.sessionTimerTexto(), QString("00:00:01"), 3000);

        windows.requestReset();
        QCOMPARE(windows.sessionTimerTexto(), QString("00:00:00"));
        QVERIFY(!windows.sessionClock()->isRunning());
        manager.shutdown();
    }

    // La reproducción ("Ver antiguos") no hace avanzar el cronómetro de la sesión en vivo.
    void replayDoesNotDriveTheClock()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        QVERIFY(manager.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        QVERIFY(!windows.sessionClock()->isRunning());
    }

    // REN-04: la ventana 2D muestra la muestra tipada del bus; un dato inválido no
    // se grafica ni cambia su indicador; "Reiniciar" deja los indicadores sin dato.
    void dashboardShowsBusSamples()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        Widget dashboard(&windows);
        dashboard.show();

        manager.processRawData(frame17() + "\n");
        QTRY_VERIFY(hasSeriesNamed(dashboard, QString::fromUtf8("Roll: 1.500 °")));
        QVERIFY(hasSeriesNamed(dashboard, QString::fromUtf8("Latitud: 4.628 °")));
        QVERIFY(hasLabel(dashboard, QString::fromUtf8("45°")));   // servo
        QCOMPARE(pointsOf(dashboard, "Latitud"), 1);

        QByteArray bad = frame17();
        bad.replace("4.62834567", "95.5");
        bad.replace("1.50,-2.25", "2.50,-2.25");
        manager.processRawData(bad + "\n");
        QTRY_VERIFY(hasSeriesNamed(dashboard, QString::fromUtf8("Roll: 2.500 °")));
        QVERIFY(hasSeriesNamed(dashboard, QString::fromUtf8("Latitud: 4.628 °")));   // sin cambio
        QCOMPARE(pointsOf(dashboard, "Latitud"), 1);                                 // no se graficó
        QCOMPARE(pointsOf(dashboard, "Roll"), 2);
        QVERIFY(hasLabelStartingWith(dashboard, "Paquete: ,-74.06412345,"));

        windows.requestReset();
        QTRY_COMPARE(pointsOf(dashboard, "Roll"), 0);
        manager.shutdown();
    }
};

QTEST_MAIN(TestAppServices)
#include "tst_app_services.moc"
