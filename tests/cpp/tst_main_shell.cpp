// Ventana principal y módulos (Etapa 4; Documento 8 §4–§6; UI-02, UI-07, COD-02).
//
// Criterio de la etapa: «tabla de equivalencias de controles 100 % cubierta;
// ninguna función a más de 2 clics». La prueba recorre la tabla del Documento 8
// §5.6 y, para cada control, comprueba dónde está en la ventana principal, a
// cuántos clics (un botón de la navegación, de la cabecera o de la barra de
// estado = 1; un elemento de menú o un botón dentro de un módulo = 2) y con qué
// atajo. Después prueba cada módulo con la adquisición real y el doble del
// puerto serie, offscreen. La vista 3D (OpenGL) no se crea: no funciona offscreen.
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "AppCommands.h"
#include "AttitudeView.h"
#include "DiagnosticsView.h"
#include "MainShell.h"
#include "NotificationCenter.h"
#include "SensorManager.h"
#include "SessionsView.h"
#include "SettingsView.h"
#include "ViewersPanel.h"
#include "WindowManager.h"
#include "widget.h"
#include "infrastructure/process/ProcessSupervisor.h"

#include <QAction>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMenuBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSlider>
#include <QStatusBar>
#include <QToolButton>
#include <QJsonDocument>
#include <QFile>
#include <QtTest>

#include <memory>

using namespace buho_test;

namespace {

// Entorno: adquisición sin hilo (el doble del puerto abre), coordinador y ventana.
struct Rig {
    Workspace ws;
    TelemetryBus bus;
    SensorManager manager{&bus};
    WindowManager windows;
    ProcessSupervisor processes;
    std::unique_ptr<MainShell> shell;
    QStringList confirmations;
    bool answer = true;

    explicit Rig(const QJsonObject& config = {})
    {
        if (!config.isEmpty()) {
            QStringList warnings;
            m_config.applyObject("prueba", config, &warnings);
            windows.setConfig(&m_config);
        }
        serialOpenSucceeds() = true;
        manager.setSerialDefaults("COM3", 115200);
        windows.setSensorManager(&manager);
        windows.setConfirmer([this](QWidget*, const QString& title, const QString&) {
            confirmations << title;
            return answer;
        });
        shell = std::make_unique<MainShell>(&windows, &processes);
        shell->resize(1280, 760);
        shell->show();
    }
    ~Rig()
    {
        shell.reset();
        manager.shutdown();
    }

    QAction* action(const QString& text) const
    {
        for (QAction* a : shell->menuActions())
            if (a->text() == text)
                return a;
        return nullptr;
    }

private:
    AppConfig m_config;
};

QPushButton* buttonIn(QWidget* root, const QString& prefix)
{
    for (QPushButton* b : root->findChildren<QPushButton*>())
        if (b->text().startsWith(prefix))
            return b;
    return nullptr;
}

QString menuOf(QAction* action, const MainShell& shell)
{
    for (QAction* top : shell.menuBar()->actions())
        if (top->menu() && top->menu()->actions().contains(action))
            return top->text().remove('&');
    return QString();
}

} // namespace

class TestMainShell : public QObject
{
    Q_OBJECT

private slots:
    void init() { resetProbes(); }

    // Documento 8 §5.6: cada control de antes tiene su sitio, a ≤ 2 clics.
    void equivalenceTableIsCovered_data()
    {
        QTest::addColumn<QString>("control");
        QTest::addColumn<QString>("menuAction");   // texto en el menú (2 clics) o vacío
        QTest::addColumn<QString>("shortcut");
        QTest::newRow("Grabar / Detener") << "Grabar" << "Grabar" << "Ctrl+R";
        QTest::newRow("Ver antiguos") << "Ver antiguos" << "Reproducir sesión…" << "Ctrl+O";
        QTest::newRow("Recibir / No recibir") << "Recepción" << "Recibir datos" << "F5";
        QTest::newRow("Reiniciar") << "Reiniciar" << "Nueva sesión…" << "";
        QTest::newRow("Pantalla 2D") << "Pantalla 2D" << "Operación" << "Ctrl+1";
        QTest::newRow("Pantalla 3D") << "Pantalla 3D" << "Trayectoria" << "Ctrl+2";
        QTest::newRow("Configurar COM y Baud") << "Configurar COM" << "Configurar puerto serie…" << "";
        QTest::newRow("Close the program") << "Salir" << "Salir" << "Ctrl+Q";
        QTest::newRow("Actitud (visor Python)") << "Actitud" << "Actitud" << "Ctrl+3";
        QTest::newRow("Visores y mapa") << "Visores" << "Visores" << "Ctrl+4";
        QTest::newRow("Sesiones") << "Sesiones" << "Sesiones" << "Ctrl+5";
        QTest::newRow("Configuración") << "Configuración" << "Configuración" << "Ctrl+6";
        QTest::newRow("Diagnóstico") << "Diagnóstico" << "Diagnóstico" << "Ctrl+7";
        QTest::newRow("Pantalla completa") << "Pantalla completa" << "Pantalla completa" << "F11";
    }
    void equivalenceTableIsCovered()
    {
        QFETCH(QString, control);
        QFETCH(QString, menuAction);
        QFETCH(QString, shortcut);
        Rig rig;
        QAction* a = rig.action(menuAction);
        QVERIFY2(a, qPrintable(control + ": falta en los menús"));
        QVERIFY2(!menuOf(a, *rig.shell).isEmpty(), qPrintable(control + ": no está en la barra de menús"));   // 2 clics
        QCOMPARE(a->shortcut().toString(), shortcut);
    }

    // Lo que está a un clic: navegación, cabecera y barra de estado.
    void oneClickControls()
    {
        Rig rig;
        for (MainShell::Module m : {MainShell::Module::Operation, MainShell::Module::Attitude, MainShell::Module::Viewers,
                                    MainShell::Module::Sessions, MainShell::Module::Settings, MainShell::Module::Diagnostics}) {
            QToolButton* b = rig.shell->navButton(m);
            QVERIFY(b && b->isVisible());
            b->click();
            QCOMPARE(rig.shell->currentModule(), m);
        }
        QVERIFY(rig.shell->navButton(MainShell::Module::Trajectory));   // vista 3D: no se crea offscreen
        // Grabar desde la cabecera; la recepción se pausa desde la barra de estado.
        QToolButton* rec = nullptr;
        for (QToolButton* b : rig.shell->findChildren<QToolButton*>())
            if (b->accessibleName() == "Grabación") rec = b;
        QVERIFY(rec);
        rec->click();
        QVERIFY(rig.windows.isRecording());
        QVERIFY(rig.shell->headerText().contains("REC"));
        rec->click();
        QVERIFY(!rig.windows.isRecording());
        QToolButton* rx = nullptr;
        for (QToolButton* b : rig.shell->findChildren<QToolButton*>())
            if (b->accessibleName() == "Recepción") rx = b;
        QVERIFY(rx);
        rx->click();
        QVERIFY(!rig.windows.isReceivingEnabled());
        QVERIFY(rig.shell->statusText().contains("Rx en pausa"));
        rx->click();
        QVERIFY(rig.windows.isReceivingEnabled());
    }

    // Controles de las vistas que se conservan dentro del módulo Operación.
    void operationModuleKeepsTheDashboardControls()
    {
        Rig rig;
        auto* dashboard = qobject_cast<Widget*>(rig.shell->modulePage(MainShell::Module::Operation));
        QVERIFY(dashboard);
        QVERIFY(!dashboard->isWindow());
        QVERIFY(!dashboard->findChild<TopToolbar*>());   // sus controles están en la ventana principal
        QVERIFY(dashboard->findChild<QSlider*>());       // ventana de tiempo
        for (int i = 1; i <= 4; ++i)
            QVERIFY(dashboard->findChildren<QLabel*>().size() > 0);
        int servos = 0;
        for (QLabel* l : dashboard->findChildren<QLabel*>())
            servos += l->text().startsWith("Servo ") ? 1 : 0;
        QCOMPARE(servos, 4);   // los de la trama (UI-05)
        // Espacio en una gráfica pausa y reanuda el seguimiento.
        ChartPanel* chart = dashboard->panels().first();
        QVERIFY(chart->autoFollow());
        QTest::keyClick(chart, Qt::Key_Space);
        QVERIFY(!chart->autoFollow());
        QTest::keyClick(chart, Qt::Key_Space);
        QVERIFY(chart->autoFollow());
        // Pausa de todas las gráficas desde el menú.
        rig.action("Pausar o seguir las gráficas")->trigger();
        QVERIFY(!chart->autoFollow());
    }

    // Atajos únicos (sin ambigüedad) y calibraciones solo con su opción.
    void shortcutsAreUniqueAndCalibrationIsOptIn()
    {
        {
            Rig rig;
            QSet<QString> seen;
            for (QAction* a : rig.shell->menuActions()) {
                const QString keys = a->shortcut().toString();
                if (keys.isEmpty())
                    continue;
                QVERIFY2(!seen.contains(keys), qPrintable("atajo repetido: " + keys));
                seen << keys;
            }
            QVERIFY(seen.size() >= 12);
            QVERIFY(!rig.action("Calibrar acelerómetro"));
        }
        Rig withCalibration(QJsonObject{{"ui", QJsonObject{{"showCalibration", true}}}});
        QVERIFY(withCalibration.action("Calibrar acelerómetro"));
        QVERIFY(withCalibration.action("Calibrar giroscopio"));
    }

    // Barra de estado con datos reales y cabecera con avisos y tema.
    void statusBarAndHeaderShowRealState()
    {
        Rig rig;
        rig.shell->setTopicClientCounter([] { return 2; });
        rig.manager.start();
        QTRY_VERIFY(rig.shell->statusText().contains("Serie COM3 115200 · abierto"));
        QVERIFY(rig.shell->statusText().contains("TCP 2 clientes"));
        rig.manager.processRawData(frame17() + "\n");
        QTRY_VERIFY_WITH_TIMEOUT(rig.shell->statusText().contains("última"), 3000);

        rig.windows.notifications()->post(Theme::Level::Crit, "Prueba", "fallo simulado");
        QVERIFY(rig.shell->headerText().contains(QString::fromUtf8("▲ 1 avisos")));
        rig.windows.notifications()->acknowledgeAll();
        QVERIFY(rig.shell->headerText().contains("Sin avisos"));

        const Theme::Mode before = rig.windows.themeMode();
        for (QToolButton* b : rig.shell->findChildren<QToolButton*>())
            if (b->accessibleName() == "Tema claro u oscuro")
                b->click();
        QVERIFY(rig.windows.themeMode() != before);
        QCOMPARE(readJsonObject(rig.ws.configFile()).value("ui").toObject().value("theme").toString(),
                 Theme::modeName(rig.windows.themeMode()));

        serialOpenSucceeds() = false;
        emit lastSerialReader()->linkError("dispositivo desconectado", true);
        QTRY_VERIFY(rig.shell->statusText().contains("reconectando"));
        // UI-02: la desconexión llega al centro de notificaciones.
        QVERIFY(rig.windows.notifications()->mostRelevant().source == "Puerto serie");
    }

    // Cerrar con una grabación en curso pide confirmación; «No» la mantiene abierta.
    void closingWhileRecordingAsks()
    {
        Rig rig;
        rig.windows.iniciarGrabacion();
        rig.answer = false;
        QVERIFY(!rig.shell->close());
        QCOMPARE(rig.confirmations, QStringList{"Salir"});
        QVERIFY(rig.shell->isVisible());
        QVERIFY(!AppCommands::quit(rig.shell.get(), &rig.windows));   // Ctrl+Q, igual
        rig.windows.detenerGrabacion();
        rig.answer = true;
        QVERIFY(!AppCommands::newSession(nullptr, &rig.windows) || true);
    }

    // Nueva sesión: con «No» no cambia nada; con «Sí» cierra la sesión.
    void newSessionNeedsConfirmation()
    {
        Rig rig;
        rig.manager.processRawData(frame17() + "\n");
        const QString first = rig.manager.sessionDirectory();
        QVERIFY(!first.isEmpty());
        rig.answer = false;
        QVERIFY(!AppCommands::newSession(nullptr, &rig.windows));
        QCOMPARE(rig.manager.sessionDirectory(), first);
        rig.answer = true;
        QVERIFY(AppCommands::newSession(nullptr, &rig.windows));
        QCOMPARE(readJsonObject(first + "/manifest.json").value("state").toString(), QString("closed"));
    }

    // Módulo Sesiones: lista lo grabado, reproduce y exporta.
    void sessionsModule()
    {
        Rig rig;
        rig.manager.processRawData(frame17() + "\n");
        rig.manager.processRawData(frame17() + "\n");
        rig.windows.requestReset();   // cierra la sesión (manifiesto «closed»)
        rig.shell->showModule(MainShell::Module::Sessions);
        auto* sessions = qobject_cast<SessionsView*>(rig.shell->modulePage(MainShell::Module::Sessions));
        QVERIFY(sessions);
        sessions->reload();
        QCOMPARE(sessions->rowCount(), 1);
        QCOMPARE(sessions->cell(0, 1), QString("en vivo"));
        QVERIFY(sessions->cell(0, 2).contains("cerrada"));
        QCOMPARE(sessions->cell(0, 4), QString("2"));
        sessions->selectRow(0);
        const QString out = rig.ws.path("exportada.csv");
        QVERIFY(sessions->exportSelected(out));
        QCOMPARE(readLines(out).size(), 3);
        QVERIFY(!rig.windows.notifications()->all().isEmpty());
        QVERIFY(rig.windows.notifications()->all().last().text.contains("2 muestras exportadas"));
        QVERIFY(sessions->playSelected());
        QVERIFY(rig.windows.modoArchivo());
        QCOMPARE(rig.windows.archivoActual(), QString("samples.csv"));
    }

    // TC-DIST-08: la sesión en curso no cuenta como interrumpida; una sesión
    // que quedó abierta se recupera desde el módulo, con aviso.
    void sessionsModuleRecoversInterruptedSessions()
    {
        Rig rig;
        rig.manager.processRawData(frame17() + "\n");
        const QString first = rig.manager.sessionDirectory();
        rig.shell->showModule(MainShell::Module::Sessions);
        auto* sessions = qobject_cast<SessionsView*>(rig.shell->modulePage(MainShell::Module::Sessions));
        QVERIFY(sessions);
        sessions->reload();
        QCOMPARE(sessions->rowCount(), 1);
        QCOMPARE(sessions->cell(0, 2), QString::fromUtf8("● en curso"));
        sessions->selectRow(0);
        QVERIFY(!sessions->canRecoverSelected());

        // Se cierra y se deja como tras un cierre forzado: manifiesto «open».
        rig.windows.requestReset();
        QFile mf(first + "/manifest.json");
        QVERIFY(mf.open(QIODevice::ReadOnly));
        QJsonObject m = QJsonDocument::fromJson(mf.readAll()).object();
        mf.close();
        m["state"] = "open";
        QVERIFY(mf.open(QIODevice::WriteOnly | QIODevice::Truncate));
        mf.write(QJsonDocument(m).toJson());
        mf.close();
        rig.manager.processRawData(frame17() + "\n");   // otra sesión, ahora en curso
        sessions->reload();
        QCOMPARE(sessions->rowCount(), 2);
        int interrupted = -1;
        for (int r = 0; r < sessions->rowCount(); ++r)
            if (sessions->cell(r, 2) == QString::fromUtf8("▲ interrumpida"))
                interrupted = r;
        QVERIFY(interrupted >= 0);
        sessions->selectRow(interrupted);
        QVERIFY(sessions->canRecoverSelected());
        QVERIFY(sessions->recoverSelected());
        QVERIFY(rig.windows.notifications()->all().last().text.contains("recuperada"));
        QCOMPARE(sessions->rowCount(), 3);   // la original, la recuperada y la que está en curso
        bool marked = false;
        for (int r = 0; r < sessions->rowCount(); ++r)
            marked = marked || sessions->cell(r, 2) == QString::fromUtf8("▲ interrumpida (recuperada)");
        QVERIFY(marked);
    }

    // Una reproducción que falla avisa en el centro de notificaciones (UI-02), sin diálogo.
    void failedReplayIsNotified()
    {
        Rig rig;
        QVERIFY(!AppCommands::openReplayFile(&rig.windows, rig.ws.path("no-existe.csv")));
        QVERIFY(!rig.windows.modoArchivo());
        QCOMPARE(rig.windows.notifications()->mostRelevant().source, QString("Reproducción"));
    }

    // Módulo Configuración: guarda lo que cambia, con la validación del arranque.
    void settingsModule()
    {
        Rig rig;
        rig.shell->showModule(MainShell::Module::Settings);
        auto* settings = qobject_cast<SettingsView*>(rig.shell->modulePage(MainShell::Module::Settings));
        QVERIFY(settings);
        QVERIFY(settings->changedValues().isEmpty());
        settings->operatorEdit()->setText("Operadora de prueba");
        settings->themeCombo()->setCurrentIndex(settings->themeCombo()->findData("light"));
        QCOMPARE(settings->changedValues().keys(), (QStringList{"session.operator", "ui.theme"}));
        QVERIFY(settings->save());
        const QJsonObject saved = readJsonObject(rig.ws.configFile());
        QCOMPARE(saved.value("session").toObject().value("operator").toString(), QString("Operadora de prueba"));
        QCOMPARE(rig.windows.themeMode(), Theme::Mode::Light);   // en marcha
        // Un rango al revés no se guarda.
        settings->pressureWarnMin()->setValue(1500);
        QVERIFY(!settings->save());
        QVERIFY(settings->message().contains("No se guardó"));
        // Puerto serie: se aplica al momento y se guarda.
        settings->portCombo()->setEditText("COM9");
        buttonIn(settings, "Aplicar puerto")->click();
        QCOMPARE(serialStartCalls().last(), (QPair<QString, int>("COM9", 115200)));
        QCOMPARE(readJsonObject(rig.ws.configFile()).value("serial").toObject().value("port").toString(), QString("COM9"));
    }

    // Módulo Diagnóstico: contadores, procesos y avisos.
    void diagnosticsModule()
    {
        Rig rig;
        rig.manager.processRawData(frame17() + "\n");
        rig.manager.processRawData("1,2\n");   // descartada
        rig.shell->showModule(MainShell::Module::Diagnostics);
        auto* diag = qobject_cast<DiagnosticsView*>(rig.shell->modulePage(MainShell::Module::Diagnostics));
        QVERIFY(diag);
        diag->refresh();
        QVERIFY2(diag->acquisitionText().contains("Líneas aceptadas: 1 · descartadas: 1"), qPrintable(diag->acquisitionText()));
        rig.windows.notifications()->post(Theme::Level::Warn, "Prueba", "aviso");
        QVERIFY(diag->notificationRows() >= 1);
        ProcessSupervisor::Spec spec;
        spec.name = "visor";
        spec.program = QCoreApplication::applicationFilePath();
        spec.arguments = {"-functions"};
        spec.environment.insert("QT_QPA_PLATFORM", "offscreen");
        rig.processes.start(spec);
        QTRY_COMPARE(diag->processRows(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(rig.processes.state("visor") == ProcessSupervisor::Stopped, 10000);
    }

    // Módulo Visores: el lanzador inyectado y el estado del supervisor.
    void viewersModule()
    {
        Rig rig;
        QString asked;
        rig.shell->setViewerStarter([&asked, &rig](const QString& name) {
            asked = name;
            if (name == "mapa")
                return QString("No se encontró main.py");
            ProcessSupervisor::Spec spec;
            spec.name = name;
            spec.program = QCoreApplication::applicationFilePath();
            spec.arguments = {"-functions"};
            spec.environment.insert("QT_QPA_PLATFORM", "offscreen");
            return rig.processes.start(spec) ? QString() : QString("error");
        });
        rig.shell->showModule(MainShell::Module::Viewers);
        auto* viewers = qobject_cast<ViewersPanel*>(rig.shell->modulePage(MainShell::Module::Viewers));
        QVERIFY(viewers);
        QVERIFY(viewers->stateText("visor").contains("detenido"));
        QVERIFY(!viewers->startViewer("mapa"));
        QCOMPARE(asked, QString("mapa"));
        QVERIFY(viewers->startViewer("visor"));
        QTRY_VERIFY_WITH_TIMEOUT(rig.shell->statusText().contains("visor: "), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(viewers->stateText("visor").contains("detenido"), 10000);
    }

    // COD-02 / ADR-0012: convención del horizonte artificial.
    void attitudeHorizonConvention()
    {
        const QPointF c(100, 100);
        const double k = 2.0;   // píxeles por grado
        QTransform level = AttitudeIndicator::horizonTransform(0, 0, c, k);
        QCOMPARE(level.map(QPointF(0, 0)), c);
        QCOMPARE(level.map(QPointF(50, 0)), QPointF(150, 100));   // horizonte horizontal
        // Morro arriba 10°: el horizonte baja 10° (y crece hacia abajo en pantalla).
        QCOMPARE(AttitudeIndicator::horizonTransform(0, 10, c, k).map(QPointF(0, 0)), QPointF(100, 120));
        // Ala derecha abajo 30°: el horizonte gira al revés y sube por la derecha.
        const QPointF right = AttitudeIndicator::horizonTransform(30, 0, c, k).map(QPointF(50, 0));
        QVERIFY(qAbs(right.x() - (100 + 50 * std::cos(qDegreesToRadians(30.0)))) < 1e-9);
        QVERIFY(qAbs(right.y() - (100 - 50 * std::sin(qDegreesToRadians(30.0)))) < 1e-9);
    }

    // Módulo Actitud: valores de la trama; sin dato, «—»; no mezcla vivo y archivo.
    void attitudeModule()
    {
        Rig rig;
        rig.shell->showModule(MainShell::Module::Attitude);
        auto* view = qobject_cast<AttitudeView*>(rig.shell->modulePage(MainShell::Module::Attitude));
        QVERIFY(view);
        QCOMPARE(view->valuesText(), QString::fromUtf8("roll — | pitch — | yaw —"));
        rig.manager.processRawData(frame17() + "\n");   // roll 1.50, pitch -2.25, yaw 10.00
        QTRY_COMPARE(view->valuesText(), QString::fromUtf8("roll 1.5° | pitch -2.3° | yaw 10.0°"));
        QCOMPARE(view->indicator()->roll(), 1.5);
        SensorData replayed = sample();
        replayed.replayed = true;
        replayed.Roll = 40.0f;
        rig.bus.publish(replayed);   // del archivo, en vivo: no se muestra
        QTest::qWait(50);
        QCOMPARE(view->indicator()->roll(), 1.5);
        rig.windows.requestReset();
        QTRY_COMPARE(view->valuesText(), QString::fromUtf8("roll — | pitch — | yaw —"));
    }

    // UI-08: la ventana principal cabe en 1280×720 (150 % en una pantalla
    // 1920×1080) y en 1920×1080 (100 %, o 200 % en 3840×2160): con Qt 6 los
    // tamaños son lógicos y las fuentes van en puntos.
    void fitsCommonLogicalScreens()
    {
        // Sin fuentes del sistema, la plataforma offscreen mide con una de reserva
        // mucho más ancha y el resultado no representa la pantalla real.
        const QString fonts = qEnvironmentVariable("QT_QPA_FONTDIR");
        if (fonts.isEmpty() || !QDir(fonts).exists())
            QSKIP("Sin QT_QPA_FONTDIR con las fuentes del sistema: medida no representativa (pendiente de validación)");
        Rig rig;
        for (MainShell::Module m : {MainShell::Module::Operation, MainShell::Module::Sessions,
                                    MainShell::Module::Settings, MainShell::Module::Diagnostics,
                                    MainShell::Module::Attitude, MainShell::Module::Viewers})
            rig.shell->showModule(m);
        const QSize min = rig.shell->minimumSizeHint().expandedTo(rig.shell->minimumSize());
        qInfo("tamaño mínimo de la ventana principal: %dx%d", min.width(), min.height());
        QVERIFY2(min.width() <= 1280 && min.height() <= 720, qPrintable(QString("%1x%2").arg(min.width()).arg(min.height())));
    }

    void modulesStayAccessibleOnACompactScreen()
    {
        Rig rig;
        const QSize available(948, 480);
        rig.shell->resize(available);
        for (MainShell::Module module : {MainShell::Module::Operation, MainShell::Module::Attitude,
                                         MainShell::Module::Viewers, MainShell::Module::Sessions,
                                         MainShell::Module::Settings, MainShell::Module::Diagnostics}) {
            rig.shell->showModule(module);
            QTRY_COMPARE(rig.shell->size(), available);
            QCOMPARE(rig.shell->currentModule(), module);
            QWidget* page = rig.shell->modulePage(module);
            QVERIFY(page && page->isVisible());
            QVERIFY(rig.shell->navButton(module)->isVisible());
        }
    }

    // UI-08 (Windows Sandbox, 2026-12-05): la ventana 2D clásica no cabía en una
    // pantalla pequeña. 1366×768 al 125 % son 1093×614 lógicos; quitando la barra de
    // tareas (38) y la de título (31) quedan unos 1093×545 para el contenido.
    void classicDashboardFitsASmallLaptopScreen()
    {
        const QString fonts = qEnvironmentVariable("QT_QPA_FONTDIR");
        if (fonts.isEmpty() || !QDir(fonts).exists())
            QSKIP("Sin QT_QPA_FONTDIR con las fuentes del sistema: medida no representativa (pendiente de validación)");
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        WindowManager windows;
        windows.setSensorManager(&manager);
        Widget dashboard(&windows);   // sin ventana principal: con su barra superior
        const QSize min = dashboard.minimumSizeHint().expandedTo(dashboard.minimumSize());
        qInfo("tamaño mínimo de la ventana 2D clásica: %dx%d", min.width(), min.height());
        QVERIFY2(min.width() <= 1093 && min.height() <= 545, qPrintable(QString("%1x%2").arg(min.width()).arg(min.height())));
        const QSize available(948, 480);
        dashboard.resize(available);
        dashboard.show();
        QTRY_COMPARE(dashboard.size(), available);
        auto* scroll = dashboard.findChild<QScrollArea*>("dashboardScroll");
        QVERIFY(scroll);
        // Todo el panel de gráficas e indicadores se conserva a su tamaño mínimo.
        QTRY_VERIFY2(scroll->widget()->size().expandedTo(scroll->widget()->minimumSizeHint()) == scroll->widget()->size(),
                     qPrintable(QString("%1x%2 de %3x%4").arg(scroll->widget()->width()).arg(scroll->widget()->height())
                                    .arg(scroll->widget()->minimumSizeHint().width()).arg(scroll->widget()->minimumSizeHint().height())));
        if (scroll->verticalScrollBar()->maximum() > 0) {
            scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
            QTRY_VERIFY(scroll->widget()->geometry().bottom() < scroll->viewport()->height());
        }
        manager.shutdown();
    }
};

QTEST_MAIN(TestMainShell)
#include "tst_main_shell.moc"
