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
#include "ExternalViewers.h"
#include "InicioWindow.h"
#include "UiLanguage.h"
#include "MainShell.h"
#include "SensorManager.h"
#include "NotificationCenter.h"
#include "WindowManager.h"
#include "SerialConfigDialog.h"
#include "widget.h"
#include "ChartPanel.h"
#include "core/session/SessionClock.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDialog>
#include <QElapsedTimer>
#include <QLabel>
#include <QSignalSpy>
#include <QTimer>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtTest>
#include <QLibraryInfo>
#include <QTranslator>

#include <functional>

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

// Muestras que recibió la gráfica (Etapa 5: lo dibujado se reduce al ancho
// de la gráfica; lo recibido se guarda en su SeriesBuffer).
qint64 samplesOf(const Widget& dashboard, const QString& seriesObjectName)
{
    for (const ChartPanel* p : dashboard.panels())
        if (p->series()->objectName() == seriesObjectName)
            return qint64(p->buffer().appended());
    return -1;
}

bool hasCheckBoxNamed(const QWidget& root, const QString& text)
{
    const auto boxes = root.findChildren<QCheckBox*>();
    for (const QCheckBox* b : boxes)
        if (b->text() == text)
            return true;
    return false;
}

bool hasLabelStartingWith(const QWidget& root, const QString& prefix)
{
    const auto labels = root.findChildren<QLabel*>();
    for (const QLabel* l : labels)
        if (l->text().startsWith(prefix))
            return true;
    return false;
}

// Ejecuta `act` sobre el diálogo modal en cuanto aparezca. Si no aparece en 5 s
// cierra los diálogos abiertos para que la prueba falle sin quedarse en exec().
void whenModalDialogShows(std::function<void(QDialog*)> act)
{
    auto* timer = new QTimer;
    QElapsedTimer started;
    started.start();
    QObject::connect(timer, &QTimer::timeout, timer, [timer, started, act] {
        if (auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            timer->stop();
            timer->deleteLater();
            act(dlg);
        } else if (started.elapsed() > 5000) {
            timer->stop();
            timer->deleteLater();
            const auto tops = QApplication::topLevelWidgets();
            for (QWidget* w : tops)
                if (auto* d = qobject_cast<QDialog*>(w))
                    d->reject();
        }
    });
    timer->start(10);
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

    // ARQ-01: con la adquisición en su hilo, las muestras que aún estaban en cola
    // al pulsar "Reiniciar" llegan antes del aviso de reinicio y no vuelven a
    // arrancar el cronómetro ni a rellenar las vistas con la sesión cerrada.
    void resetIsNotUndoneByQueuedSamples()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        manager.start();
        const QPointer<SerialReader> reader = lastSerialReader();
        QVERIFY(reader);
        QSignalSpy reset(&windows, &WindowManager::dataResetRequested);

        for (int i = 0; i < 50; ++i)
            emit reader->dataReceived(frame17() + "\n");   // en cola del hilo de adquisición
        windows.requestReset();
        QTRY_COMPARE(reset.count(), 1);
        QTest::qWait(100);   // nada más en camino
        QVERIFY(!windows.sessionClock()->isRunning());
        QCOMPARE(windows.sessionTimerTexto(), QString("00:00:00"));
        manager.shutdown();
    }

    // ARQ-02: el diálogo de puerto serie funciona sin ninguna ventana abierta
    // (antes era un método de la ventana 2D) y aplica el puerto elegido.
    void serialDialogWorksWithoutAnyWindow()
    {
        Workspace ws;   // BUHO_CONFIG: la elección se guarda en un archivo temporal
        QVERIFY(ws.isValid());
        serialOpenSucceeds() = true;
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);

        whenModalDialogShows([](QDialog* dlg) { dlg->reject(); });
        windows.abrirDialogoSerial();
        QVERIFY(serialStartCalls().isEmpty());   // cancelar no cambia nada

        bool filled = false;
        whenModalDialogShows([&filled](QDialog* dlg) {
            // UI-12 (Etapa 4): puerto y baudios; sin selector de sistema operativo ni
            // puertos inventados (/dev/pts/0-31, COM1-100): solo los que existen.
            const auto combos = dlg->findChildren<QComboBox*>();
            bool realPorts = combos.size() == 2 && combos[0]->isEditable()
                             && combos[0]->count() == int(SerialConfigDialog::availablePorts().size());
            for (int i = 0; realPorts && i < combos[0]->count(); ++i)
                realPorts = !combos[0]->itemText(i).startsWith("/dev/pts/");
            if (realPorts) {
                combos[0]->setEditText("COM7");   // un puerto virtual se escribe a mano
                combos[1]->setCurrentIndex(combos[1]->findData(57600));
                filled = true;
                dlg->accept();
            } else {
                dlg->reject();
            }
        });
        windows.abrirDialogoSerial();
        QVERIFY(filled);
        QCOMPARE(serialStartCalls().size(), 1);
        QCOMPARE(serialStartCalls().last(), (QPair<QString, int>("COM7", 57600)));
        QCOMPARE(manager.currentPort(), QString("COM7"));
        QCOMPARE(manager.currentBaud(), 57600);

        // COM-05: la elección queda en el archivo del usuario para el próximo arranque.
        const QJsonObject saved = QJsonDocument::fromJson(readAll(ws.configFile())).object();
        QCOMPARE(saved.value("serial").toObject().value("port").toString(), QString("COM7"));
        QCOMPARE(saved.value("serial").toObject().value("baud").toInt(), 57600);
        manager.shutdown();
    }

    // La configuración llega a los servicios: plazo de «señal perdida» y límites
    // de presión de la ventana 2D (DAT-17).
    void windowManagerAppliesTheConfiguration()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        AppConfig config;
        QStringList warnings;
        config.applyObject("prueba", QJsonObject{{"session", QJsonObject{{"signalTimeoutS", 1}}}}, &warnings);
        QVERIFY(warnings.isEmpty());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setConfig(&config);
        windows.setSensorManager(&manager);
        QCOMPARE(windows.sessionClock()->signalTimeoutMs(), 1000);
        manager.processRawData(frame17() + "\n");
        QTRY_VERIFY_WITH_TIMEOUT(windows.sessionClock()->isSignalLost(), 3000);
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
        QSignalSpy done(&manager, &SensorManager::replayFinished);
        QVERIFY(manager.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        QVERIFY(done.wait(10000));   // asíncrona desde la Etapa 3 (REN-06)
        QVERIFY(!windows.sessionClock()->isRunning());
    }

    // REN-06 con la ventana 2D real: en modo archivo aparecen la velocidad y la
    // pausa, las gráficas empiezan vacías (el archivo tiene su propio eje de
    // tiempo) y se llenan con la reproducción; una muestra en vivo que llegue
    // mientras tanto no se mezcla con el archivo, ni una del archivo con el vivo.
    void replayFillsTheDashboardWithoutMixingLiveSamples()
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
        QTRY_COMPARE(pointsOf(dashboard, "Roll"), 1);
        QComboBox* speed = dashboard.findChild<QComboBox*>();
        QVERIFY(speed);
        QVERIFY(!speed->isVisible());
        QCOMPARE(speed->currentText(), QString::fromUtf8("Máx"));

        QSignalSpy done(&manager, &SensorManager::replayFinished);
        QVERIFY(manager.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        windows.setModoArchivo(true, "raw_telemetry.csv");
        QCOMPARE(pointsOf(dashboard, "Roll"), 0);
        QVERIFY(speed->isVisible());
        bus.publish(sample());   // en vivo, durante el archivo: no se grafica
        QVERIFY(done.wait(30000));
        QTRY_COMPARE(samplesOf(dashboard, "Roll"), qint64(1888));
        QTRY_VERIFY(pointsOf(dashboard, "Roll") > 0);
        QVERIFY(pointsOf(dashboard, "Roll") <= 1888);   // reducido al ancho, nunca más

        windows.requestReset();
        windows.setModoArchivo(false);
        SensorData old = sample();
        old.replayed = true;
        bus.publish(old);        // del archivo, ya en vivo: tampoco
        QTRY_COMPARE(pointsOf(dashboard, "Roll"), 0);
        QTest::qWait(50);
        QCOMPARE(pointsOf(dashboard, "Roll"), 0);
        QVERIFY(!speed->isVisible());
        manager.shutdown();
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
        QTRY_VERIFY(hasSeriesNamed(dashboard, QString::fromUtf8("Roll: 1.50 °")));
        QVERIFY(hasSeriesNamed(dashboard, QString::fromUtf8("Latitud: 4.628346 °")));
        QVERIFY(hasLabel(dashboard, QString::fromUtf8("45°")));   // servo
        QCOMPARE(pointsOf(dashboard, "Latitud"), 1);

        QByteArray bad = frame17();
        bad.replace("4.62834567", "95.5");
        bad.replace("1.50,-2.25", "2.50,-2.25");
        manager.processRawData(bad + "\n");
        QTRY_VERIFY(hasSeriesNamed(dashboard, QString::fromUtf8("Roll: 2.50 °")));
        QVERIFY(hasSeriesNamed(dashboard, QString::fromUtf8("Latitud: 4.628346 °")));   // sin cambio
        QCOMPARE(pointsOf(dashboard, "Latitud"), 1);                                 // no se graficó
        QCOMPARE(pointsOf(dashboard, "Roll"), 2);
        QVERIFY(hasLabelStartingWith(dashboard, "Paquete: ,-74.06412345,"));

        windows.requestReset();
        QTRY_COMPARE(pointsOf(dashboard, "Roll"), 0);
        manager.shutdown();
    }

    // COM-05: el indicador COM muestra el estado real del enlace, también en una
    // ventana abierta cuando la adquisición ya estaba en marcha.
    void dashboardShowsTheSerialLinkState()
    {
        serialOpenSucceeds() = true;
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        manager.start();
        QTRY_COMPARE(manager.linkState(), int(SensorManager::Open));

        Widget dashboard(&windows);   // abierta después de conectar
        const QString port = manager.currentPort();
        QVERIFY(hasLabel(dashboard, " " + port));
        QVERIFY(hasLabel(dashboard, " 115200"));

        serialOpenSucceeds() = false;
        emit lastSerialReader()->linkError("dispositivo desconectado", true);
        QTRY_VERIFY(hasLabel(dashboard, " " + port + " (reconectando)"));
        manager.shutdown();
    }

    // ARQ-03, COM-10: qué reciben los visores externos al lanzarse supervisados.
    void legacyViewerGetsTheRealTelemetryAddress()
    {
        const ProcessSupervisor::Spec spec =
            ExternalViewers::legacyViewerSpec("D:/visor/FRECCIA_XAE.exe", "127.0.0.1", 5055, "D:/datos/logs", {}, {}, 5056);
        QCOMPARE(spec.name, QString("visor"));
        QCOMPARE(spec.program, QString("D:/visor/FRECCIA_XAE.exe"));
        QCOMPARE(spec.arguments, (QStringList{"127.0.0.1", "5055"}));   // client_viewer.py [host] [puerto]
        QCOMPARE(spec.environment.value("BUHO_TOPIC_PORT"), QString("5055"));
        QCOMPARE(spec.environment.value("BUHO_VIEWER_V1_PORT"), QString("5056"));
        QVERIFY(spec.workingDirectory.isEmpty());   // busca su STL relativo al de la app
        QCOMPARE(int(spec.restart), int(ProcessSupervisor::RestartPolicy::OnFailure));
        QCOMPARE(spec.logFile, QString("D:/datos/logs/visor.log"));
    }

    void offlineMapGetsPortsTelemetryAndTiles()
    {
        ExternalViewers::OfflineMap map;
        map.python = "C:/Python/python.exe";
        map.script = QStringLiteral(BUHO_SOURCE_ROOT "/Source_Files/PyWindow/main.py");
        const ProcessSupervisor::Spec spec =
            ExternalViewers::offlineMapSpec(map, "127.0.0.1", 5055, "D:/mapas/colombia.mbtiles", "D:/datos/logs");
        QCOMPARE(spec.name, QString("mapa"));
        QCOMPARE(spec.program, QString("C:/Python/python.exe"));
        QCOMPARE(spec.arguments, (QStringList{map.script}));
        QCOMPARE(spec.workingDirectory, QFileInfo(map.script).absolutePath());
        const QProcessEnvironment& env = spec.environment;
        QCOMPARE(env.value("FRECCIA_TCP_HOST"), QString("127.0.0.1"));
        QCOMPARE(env.value("FRECCIA_TCP_PORT"), QString("5055"));
        QCOMPARE(env.value("BUHO_TOPIC_PORT"), QString("5055"));
        QCOMPARE(env.value("FRECCIA_MBTILES_PATH"), QString("D:/mapas/colombia.mbtiles"));
        const int flask = env.value("FRECCIA_FLASK_PORT").toInt();
        const int tiles = env.value("FRECCIA_TILESERVER_PORT").toInt();
        QVERIFY(flask > 0 && tiles > 0 && flask != tiles);   // puertos dinámicos (ADR-0007)
        QCOMPARE(env.value("PYTHONUNBUFFERED"), QString("1"));
        QCOMPARE(spec.logFile, QString("D:/datos/logs/mapa.log"));

        // Sin .mbtiles configurado lo busca el propio mapa.
        const ProcessSupervisor::Spec withoutTiles =
            ExternalViewers::offlineMapSpec(map, "127.0.0.1", 5055, QString(), "D:/datos/logs", 6001, 6002);
        QVERIFY(!withoutTiles.environment.contains("FRECCIA_MBTILES_PATH"));
        QCOMPARE(withoutTiles.environment.value("FRECCIA_FLASK_PORT"), QString("6001"));
        QCOMPARE(withoutTiles.environment.value("FRECCIA_TILESERVER_PORT"), QString("6002"));
    }

    // 2026-12-05: el visor muestra el mapa 3D (2/3) y el ángulo de ataque (1/3).
    // Abrirlo arranca el servidor del mapa sin ventana y le pasa su dirección.
    void viewerOpensWithItsMapServer()
    {
        AppConfig config;
        QStringList warnings;
        config.applyObject("prueba", QJsonObject{{"map", QJsonObject{
            {"python", QCoreApplication::applicationFilePath()},   // un ejecutable que existe
            {"script", QStringLiteral(BUHO_SOURCE_ROOT "/Source_Files/PyWindow/main.py")}}}}, &warnings);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join("; ")));
        const ExternalViewers::ViewerLaunch plan =
            ExternalViewers::planViewerLaunch(config, "127.0.0.1", 5055, "D:/datos/logs");
        QVERIFY(plan.startMapServer);
        QVERIFY(plan.mapProblem.isEmpty());
        QCOMPARE(plan.mapServer.name, QString("mapa"));
        QVERIFY(plan.mapServer.arguments.contains("--headless"));   // sin ventana pywebview
        const QString flask = plan.mapServer.environment.value("FRECCIA_FLASK_PORT");
        QCOMPARE(plan.mapUrl, QString("http://127.0.0.1:%1/").arg(flask));

        const ProcessSupervisor::Spec viewer = ExternalViewers::legacyViewerSpec(
            "D:/visor/FRECCIA_XAE.exe", "127.0.0.1", 5055, "D:/datos/logs", plan.mapUrl, plan.mapProblem);
        QCOMPARE(viewer.environment.value("BUHO_MAP_URL"), plan.mapUrl);
        QVERIFY(!viewer.environment.contains("BUHO_MAP_PROBLEM"));
    }

    void viewerUsesARunningMapServerOrExplainsWhyThereIsNone()
    {
        AppConfig config;
        QStringList warnings;
        config.applyObject("prueba", QJsonObject{{"map", QJsonObject{{"url", "http://127.0.0.1:5001/"}}}}, &warnings);
        ExternalViewers::ViewerLaunch plan = ExternalViewers::planViewerLaunch(config, "127.0.0.1", 5055, "D:/logs");
        QVERIFY(!plan.startMapServer);   // map.url: p. ej. los contenedores de deployment/docker
        QCOMPARE(plan.mapUrl, QString("http://127.0.0.1:5001/"));

        AppConfig sinPython;
        sinPython.applyObject("prueba", QJsonObject{{"map", QJsonObject{{"python", "D:/no/existe/python.exe"}}}},
                              &warnings);
        plan = ExternalViewers::planViewerLaunch(sinPython, "127.0.0.1", 5055, "D:/logs");
        QVERIFY(!plan.startMapServer);
        QVERIFY(plan.mapUrl.isEmpty());
        QVERIFY(plan.mapProblem.contains("Python"));
        const ProcessSupervisor::Spec viewer = ExternalViewers::legacyViewerSpec(
            "D:/visor/FRECCIA_XAE.exe", "127.0.0.1", 5055, "D:/logs", plan.mapUrl, plan.mapProblem);
        QCOMPARE(viewer.environment.value("BUHO_MAP_PROBLEM"), plan.mapProblem);   // el visor lo muestra
        QVERIFY(!viewer.environment.contains("BUHO_MAP_URL"));
    }

    // Un campo fuera de rango de forma sostenida se avisa (una vez por episodio):
    // no se dibuja, y sin el aviso la vista parecía averiada (uso real del
    // 2026-12-06 con la misión orbital y las reglas normales).
    void sustainedInvalidFieldIsReportedOnce()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        const auto frames = [&](double altitude, int n) {
            for (int i = 0; i < n; ++i)
                manager.processRawData("4.6286,-74.0646,2026-12-06,12:00:00,1,9,0.8,0,0,0,90,90,90,90,"
                                       + QByteArray::number(altitude) + ",744,22\n");
        };
        const auto quality = [&] {
            QList<Notification> out;
            for (const Notification& n : windows.notifications()->all())
                if (n.source == "Calidad de datos")
                    out << n;
            return out;
        };
        frames(400000, 5);
        frames(100, 3);
        QTest::qWait(50);
        QCOMPARE(quality().size(), 0);   // un rato corto no molesta
        frames(400000, 40);
        QTRY_COMPARE(quality().size(), 1);
        QTest::qWait(50);
        QCOMPARE(quality().size(), 1);
        QCOMPARE(quality().first().count, 1);
        QVERIFY2(quality().first().text.startsWith("Altura fuera del rango admitido (400000.0 m)"),
                 qPrintable(quality().first().text));
        QVERIFY(quality().first().action.contains("mision_orbital"));
        manager.shutdown();
    }

    // El .mbtiles (decenas de GB) está en el Escritorio: la app lo busca ahí y
    // se lo pasa al servidor del mapa; map.mbtiles manda si está configurado.
    void mapTilesAreTakenFromTheDesktop()
    {
        QTemporaryDir desktop;
        QVERIFY(desktop.isValid());
        AppConfig config;
        QCOMPARE(ExternalViewers::findMbtiles(config, desktop.path()), QString());   // no hay ninguno

        const auto touch = [&](const QString& name) {
            QFile f(desktop.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
        };
        touch("b-otro.mbtiles");
        QCOMPARE(ExternalViewers::findMbtiles(config, desktop.path()),
                 QDir::toNativeSeparators(desktop.filePath("b-otro.mbtiles")));
        touch(QString::fromLatin1(ExternalViewers::kDefaultMbtilesName));   // el de siempre, primero
        QCOMPARE(ExternalViewers::findMbtiles(config, desktop.path()),
                 QDir::toNativeSeparators(desktop.filePath(QString::fromLatin1(ExternalViewers::kDefaultMbtilesName))));

        QStringList warnings;
        config.applyObject("prueba", QJsonObject{{"map", QJsonObject{{"mbtiles", "E:/mapas/region.mbtiles"}}}}, &warnings);
        QCOMPARE(ExternalViewers::findMbtiles(config, desktop.path()), QString("E:/mapas/region.mbtiles"));

        // Y llega al servidor del mapa (FRECCIA_MBTILES_PATH).
        ExternalViewers::OfflineMap map;
        map.python = "python";
        map.script = "D:/app/PyWindow/main.py";
        const ProcessSupervisor::Spec spec = ExternalViewers::offlineMapSpec(
            map, "127.0.0.1", 5055, ExternalViewers::findMbtiles(config, desktop.path()), "D:/logs");
        QCOMPARE(spec.environment.value("FRECCIA_MBTILES_PATH"), QString("E:/mapas/region.mbtiles"));
    }

    void viewersConnectToTheListeningAddress()
    {
        QCOMPARE(ExternalViewers::clientHost("127.0.0.1"), QString("127.0.0.1"));
        QCOMPARE(ExternalViewers::clientHost("0.0.0.0"), QString("127.0.0.1"));
        QCOMPARE(ExternalViewers::clientHost("::"), QString("127.0.0.1"));
        QCOMPARE(ExternalViewers::clientHost("no-es-una-ip"), QString("127.0.0.1"));
        QCOMPARE(ExternalViewers::clientHost("192.168.10.20"), QString("192.168.10.20"));
    }

    void viewersAreFoundFromTheConfiguration()
    {
        const QString existing = QCoreApplication::applicationFilePath();   // cualquier archivo que exista
        AppConfig config;
        QStringList warnings;
        config.applyObject("prueba", QJsonObject{
            {"viewer", QJsonObject{{"path", existing}}},
            {"map", QJsonObject{{"python", existing},
                                {"script", QStringLiteral(BUHO_SOURCE_ROOT "/Source_Files/PyWindow/main.py")}}},
        }, &warnings);
        QVERIFY(warnings.isEmpty());
        QCOMPARE(ExternalViewers::findLegacyViewer(config), QFileInfo(existing).absoluteFilePath());
        const ExternalViewers::OfflineMap map = ExternalViewers::findOfflineMap(config);
        QVERIFY2(map.problem.isEmpty(), qPrintable(map.problem));
        QCOMPARE(map.python, QFileInfo(existing).absoluteFilePath());
        QVERIFY(map.script.endsWith("PyWindow/main.py"));

        AppConfig missing;
        missing.applyObject("prueba", QJsonObject{{"map", QJsonObject{{"python", "buho-no-existe-python"}}}}, &warnings);
        QVERIFY(ExternalViewers::findOfflineMap(missing).problem.contains("map.python"));
    }

    // Sin ventana principal (ui.shell = false, por defecto) cada vista es una
    // ventana propia, como siempre; la acción 2D de la barra la trae al frente.
    void withoutShellViewsAreSeparateWindows()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        QVERIFY(!windows.config()->shellEnabled());
        windows.openView(WindowManager::View::Dashboard2D);
        QVERIFY(!windows.widget());   // sin adquisición no hay vista
        windows.setSensorManager(&manager);
        windows.openView(WindowManager::View::Dashboard2D);
        QPointer<Widget> dashboard = windows.widget();
        QVERIFY(dashboard && dashboard->isWindow() && dashboard->isVisible());
        windows.openView(WindowManager::View::Dashboard2D);
        QCOMPARE(windows.widget(), dashboard.data());   // la misma, no una segunda
        delete dashboard.data();
        manager.shutdown();
    }

    // Con ui.shell la vista va en un módulo de la ventana principal, con su
    // barra de estado: enlace serie, recepción, grabación y visores externos.
    void shellHostsTheViewsAndShowsTheState()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        serialOpenSucceeds() = true;
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        manager.start();
        QTRY_COMPARE(manager.linkState(), int(SensorManager::Open));

        ProcessSupervisor processes;
        MainShell shell(&windows, &processes);
        windows.setShell(&shell);
        windows.openView(WindowManager::View::Dashboard2D);
        windows.openView(WindowManager::View::Dashboard2D);
        QCOMPARE(shell.viewCount(), 1);
        QVERIFY(windows.widget() && !windows.widget()->isWindow());   // dentro de la pestaña
        QVERIFY2(shell.statusText().contains("Serie " + manager.currentPort() + " ") && shell.statusText().contains("· abierto"), qPrintable(shell.statusText()));

        windows.iniciarGrabacion();
        QVERIFY(shell.statusText().contains(QString::fromUtf8("● REC ")));
        QVERIFY(!shell.statusText().contains("REC no"));
        windows.detenerGrabacion();
        QVERIFY(shell.statusText().contains("REC no"));

        ProcessSupervisor::Spec spec;
        spec.name = "visor";
        spec.program = QCoreApplication::applicationFilePath();   // termina enseguida
        spec.arguments = {"-functions"};
        spec.environment.insert("QT_QPA_PLATFORM", "offscreen");
        QSignalSpy finished(&processes, &ProcessSupervisor::finished);
        processes.start(spec);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QVERIFY2(shell.statusText().contains("visor: detenido"), qPrintable(shell.statusText()));

        serialOpenSucceeds() = false;
        emit lastSerialReader()->linkError("dispositivo desconectado", true);
        QTRY_VERIFY(shell.statusText().contains("reconectando"));
        manager.shutdown();
    }

    // La ventana de inicio ya no lanza procesos: entrega la selección validada.
    void startWindowHandsOverTheSelection()
    {
        const QString existing = QCoreApplication::applicationFilePath();
        AppConfig config;
        QStringList warnings;
        config.applyObject("prueba", QJsonObject{{"viewer", QJsonObject{{"path", existing}}}}, &warnings);
        WindowManager windows;
        windows.setConfig(&config);
        InicioWindow inicio(&windows);
        std::vector<InicioWindow::Seleccion> received;
        connect(&inicio, &InicioWindow::iniciar, this,
                [&received](const InicioWindow::Seleccion& s) { received.push_back(s); });

        QCheckBox* box2D = nullptr;
        QCheckBox* boxViewer = nullptr;
        for (QCheckBox* box : inicio.findChildren<QCheckBox*>()) {
            if (box->text().contains("2D")) box2D = box;
            if (box->text().contains("ángulo de ataque")) boxViewer = box;
        }
        QVERIFY(box2D && boxViewer);
        // Una opción por ventana (2026-12-05): gráficas, trayectoria y cámaras, mapa 3D y
        // ángulo de ataque. El mapa 2D y el mapa suelto ya no son opciones.
        QCOMPARE(inicio.findChildren<QCheckBox*>().size(), 4);
        QVERIFY(hasCheckBoxNamed(inicio, "Modo vuelo (lanzamiento y recuperación)"));   // 2026-12-25
        QVERIFY(hasCheckBoxNamed(inicio, "Trayectoria 3D y cámaras"));
        QVERIFY(hasCheckBoxNamed(inicio, "Mapa 3D y ángulo de ataque"));
        QPushButton* start = nullptr;
        for (QPushButton* b : inicio.findChildren<QPushButton*>())
            if (b->text().startsWith("Iniciar")) start = b;
        QVERIFY(start && !start->isEnabled());

        box2D->setChecked(true);
        boxViewer->setChecked(true);
        QVERIFY(start->isEnabled());
        start->click();
        QCOMPARE(received.size(), size_t(1));
        QVERIFY(received[0].abrir2D);
        QVERIFY(!received[0].abrir3D);
        QCOMPARE(received[0].visor, QFileInfo(existing).absoluteFilePath());
    }

    // UI-11: los botones estándar de Qt («Yes», «No»...) salían en inglés en una
    // interfaz en español. La traducción de Qt los pone en español.
    void qtStandardButtonsAreInSpanish()
    {
        QCOMPARE(QCoreApplication::translate("QPlatformTheme", "&Yes"), QString("&Yes"));   // sin traducción
        const QString loaded = UiLanguage::installQtSpanish(*QCoreApplication::instance(),
                                                            {QLibraryInfo::path(QLibraryInfo::TranslationsPath)});
        QVERIFY2(loaded.endsWith("qtbase_es.qm"), qPrintable(loaded));
        QCOMPARE(QCoreApplication::translate("QPlatformTheme", "&Yes"), QString("&Sí"));
        QCOMPARE(QCoreApplication::translate("QPlatformTheme", "Cancel"), QString("Cancelar"));
        // Sin archivo: no falla, devuelve vacío.
        QVERIFY(UiLanguage::installQtSpanish(*QCoreApplication::instance(), {"D:/no/existe"}).isEmpty());
        for (QTranslator* tr : QCoreApplication::instance()->findChildren<QTranslator*>()) {
            QCoreApplication::removeTranslator(tr);
            delete tr;
        }
    }

    // UI-09 (Windows Sandbox, 2026-12-05): en la ventana 2D clásica las gráficas
    // salían con el fondo blanco por defecto de Qt Charts y el texto del tema
    // oscuro (claro sobre blanco): el tema se aplicaba antes de setChart y el
    // fondo no llegaba al QChart. En la ventana única lo tapaba un cambio de tema.
    void chartOnlyPrefetchesHistoryDuringManualNavigation()
    {
        ChartPanel panel(DashboardViewModel::charts().first(), Theme::Mode::Dark);
        panel.resize(400, 240);
        for (int i = 0; i <= 600; ++i)
            panel.addPoint({0, double(i), double(i % 50), {}, 0}, 60);
        panel.refresh();
        QVERIFY(panel.series()->at(0).x() >= 539);
        QCOMPARE(panel.series()->at(panel.series()->count() - 1).x(), 600.0);
        const int activePoints = panel.series()->count();
        panel.setAutoFollow(false);
        panel.reframe(60);
        QVERIFY(panel.series()->at(0).x() <= 480);
        QVERIFY(panel.series()->count() > activePoints);
        QCOMPARE(panel.buffer().appended(), quint64(601));

        panel.clear();
        panel.addPoint({0, 20.0, 1.0, {}, 0}, 60);
        panel.addPoint({0, 90.0, 10.0, {}, 0}, 60);
        panel.refresh();
        QCOMPARE(panel.series()->count(), 2);
        QCOMPARE(panel.series()->at(0), QPointF(20, 1));
    }

    void chartPanelPaintsTheThemeBackgroundFromTheStart()
    {
        for (Theme::Mode mode : {Theme::Mode::Dark, Theme::Mode::Light}) {
            ChartPanel panel(DashboardViewModel::charts().first(), mode);
            const Theme::Palette& p = Theme::palette(mode);
            QCOMPARE(panel.chart()->backgroundBrush().color(), p.surface);
            QCOMPARE(panel.chart()->axes(Qt::Horizontal).first()->titleBrush().color(), p.text);
        }
    }

    // UI-08 (Windows Sandbox, 2026-12-05): con un mínimo explícito de 480×320 y el
    // resize(300, 150) de main.cpp, la ventana quedaba por debajo de lo que pide
    // su contenido y a 125 % se cortaban las opciones y los botones.
    void startWindowIsNeverSmallerThanItsContent()
    {
        AppConfig config;
        WindowManager windows;
        windows.setConfig(&config);

        // Como la abre main.cpp: sin resize, nada recortado.
        InicioWindow inicio(&windows);
        inicio.show();
        QVERIFY(QTest::qWaitForWindowExposed(&inicio));
        // Casillas y botones tienen política vertical fija: su alto es el de sizeHint.
        for (QAbstractButton* b : inicio.findChildren<QAbstractButton*>())
            QVERIFY2(b->height() >= b->sizeHint().height() && b->width() >= b->minimumSizeHint().width(),
                     qPrintable(QString("%1: %2×%3, necesita %4×%5; ventana %6×%7")
                                    .arg(b->text()).arg(b->width()).arg(b->height())
                                    .arg(b->minimumSizeHint().width()).arg(b->sizeHint().height())
                                    .arg(inicio.width()).arg(inicio.height())));

        // Ningún llamador puede dejarla por debajo del mínimo del contenido (el
        // fallo era el ancho: 480 frente a ~550). El alto mínimo de Qt no cuenta
        // el título con ajuste de línea (heightForWidth), así que ahí solo se
        // exige el mínimo del layout.
        InicioWindow pequena(&windows);
        pequena.resize(300, 150);
        pequena.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pequena));
        const QSize need = pequena.layout()->totalMinimumSize();
        QVERIFY2(pequena.width() >= need.width() && pequena.height() >= need.height(),
                 qPrintable(QString("ventana %1×%2, contenido %3×%4")
                                .arg(pequena.width()).arg(pequena.height()).arg(need.width()).arg(need.height())));
    }
};

QTEST_MAIN(TestAppServices)
#include "tst_app_services.moc"
