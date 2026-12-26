#include "InicioWindow.h"
#include "DeploymentCheck.h"
#include "WindowManager.h"
#include "VideoSubsystem.h"
#include "ExternalViewers.h"
#include "MainShell.h"
#include "NotificationCenter.h"
#include "core/bus/TelemetryBus.h"
#include "core/config/AppConfig.h"
#include "core/quality/QualityRules.h"
#include "infrastructure/process/ProcessSupervisor.h"
#include "infrastructure/publish/DataTopic.h"
#include "infrastructure/publish/MobileServer.h"
#include "infrastructure/logging/AppLog.h"
#include "infrastructure/storage/DataPaths.h"
#include "infrastructure/storage/SessionTools.h"
#include "UiLanguage.h"

#include <QCoreApplication>
#include <QApplication>
#include <QCommandLineParser>
#include <QDebug>
#include <QFileInfo>
#include <QMessageBox>
#include <QTimer>

#include <memory>

// Raíz de composición (Etapa 2, ADR-0001; ARQ-07).
//
// Aquí se crea cada pieza con propietario explícito (la aplicación) y se inyecta
// en quien la usa: no quedan singletons. Al salir (aboutToQuit) el coordinador
// cierra la grabación, SensorManager vacía y cierra la sesión y espera a su hilo,
// y ProcessSupervisor detiene los visores externos; al destruirse,
// VideoSubsystem detiene los canales de video y sus procesos ffmpeg. Si la
// aplicación termina de forma anómala, el Job Object de Windows mata igualmente
// a todos sus procesos hijos (ADR-0007).
namespace {

// Configuración (Etapa 2, ADR-0008): valores por defecto -> perfil -> archivo del
// usuario -> variables de entorno -> argumentos.
AppConfig cargarConfiguracion(QStringList& avisos, QString* autodiagnostico)
{
    QCommandLineParser cli;
    cli.setApplicationDescription(QCoreApplication::translate("main", "XAE_003_Telemetry: estación de tierra de telemetría, aplicación 003 de XAE"));
    const QCommandLineOption ayuda = cli.addHelpOption();
    const QCommandLineOption archivo("config", "Archivo de configuración del usuario.", "ruta");
    const QCommandLineOption perfil("profile", "Perfil de configuración (config/profiles/<nombre>.json).", "nombre");
    const QCommandLineOption clave("set", "Cambia una clave; se puede repetir. Ej.: --set serial.port=COM5", "clave=valor");
    // Etapa 6: comprueba la instalación sin abrir ventanas y escribe un informe.
    const QCommandLineOption prueba("self-test", "Autodiagnóstico de la instalación; escribe el informe en <archivo> y sale.",
                                    "archivo");
    cli.addOptions({archivo, perfil, clave, prueba});
    if (!cli.parse(QCoreApplication::arguments()))
        qWarning().noquote() << "Argumentos:" << cli.errorText();   // la aplicación arranca igual
    if (cli.isSet(ayuda))
        cli.showHelp(0);

    AppConfig::LoadRequest request;
    request.userFile = cli.value(archivo);
    request.profile = cli.value(perfil);
    request.profileDirs = {QCoreApplication::applicationDirPath() + "/config/profiles"};
    request.assignments = cli.values(clave);
    if (autodiagnostico)
        *autodiagnostico = cli.value(prueba);
    AppConfig config = AppConfig::load(request, &avisos);
    for (const QString& aviso : std::as_const(avisos))
        qWarning().noquote() << "Configuración:" << aviso;
    return config;
}

// Visores externos supervisados (ADR-0007): sin bloquear la interfaz, con
// reinicio si fallan, registro en <datos>/logs y parada al salir.
// Etapa 4 (UI-02): el fallo va al centro de notificaciones; solo si no hay
// ninguna ventana que lo muestre («solo mapa»), además a un diálogo.
ProcessSupervisor* crearSupervisor(QApplication& a, WindowManager* windows)
{
    auto* procesos = new ProcessSupervisor(&a);
    QObject::connect(&a, &QCoreApplication::aboutToQuit, procesos, &ProcessSupervisor::stopAll);
    QObject::connect(procesos, &ProcessSupervisor::warningReported, &a,
                     [windows](const QString& nombre, const QString& mensaje) {
        windows->notifications()->post(Theme::Level::Warn,
                                       nombre == QLatin1String("visor") ? QCoreApplication::translate("main", "Visor") : QCoreApplication::translate("main", "Mapa"),
                                       mensaje, QCoreApplication::translate("main", "Registro: %1/%2.log").arg(DataPaths::logsDir(), nombre));
    });
    QObject::connect(procesos, &ProcessSupervisor::finished, &a,
                     [procesos, windows](const QString& nombre, int, bool fallo) {
        // El servidor del mapa existe para el visor: se detiene con él.
        if (nombre == QLatin1String("visor"))
            procesos->stop(QStringLiteral("mapa"));
        if (!fallo)
            return;
        const QString texto = QCoreApplication::translate("main", "El proceso «%1» terminó con error: %2").arg(nombre, procesos->lastError(nombre));
        const QString registro = QCoreApplication::translate("main", "Registro: %1/%2.log").arg(DataPaths::logsDir(), nombre);
        windows->notifications()->post(Theme::Level::Crit, QCoreApplication::translate("main", "Proceso externo"), texto, registro);
        if (!windows->widget() && !windows->graph3D() && !windows->flightView() && !windows->shell())
            QMessageBox::warning(nullptr, QCoreApplication::translate("main", "Visor externo"), texto + "\n\n" + registro);
    });
    return procesos;
}

// Adquisición, publicación TCP y video. Devuelve el publicador (para el puerto real).
struct Servicios {
    DataTopic* topic = nullptr;     // CSV para visores y clientes anteriores
    DataTopic* topicV1 = nullptr;   // contrato v1
};

Servicios iniciarServicios(QApplication& a, const AppConfig& config, WindowManager* windows)
{
    // El bus lleva las muestras tipadas a las vistas y al publicador TCP de los
    // visores Python (127.0.0.1:5000, SEG-01).
    auto* bus = new TelemetryBus(&a);
    const auto startTopic = [&](quint16 port, DataTopic::Format format) {
        auto* publisher = new DataTopic(bus, config.topicBind(), port, format, &a);
        if (publisher->isListening())
            return publisher;
        delete publisher;
        publisher = new DataTopic(bus, config.topicBind(), 0, format, &a);
        windows->notifications()->post(Theme::Level::Warn, QCoreApplication::translate("main", "Telemetría TCP"),
            publisher->isListening()
                ? QCoreApplication::translate("main", "El puerto %1 no está disponible; esta copia publica en el %2").arg(port).arg(publisher->serverPort())
                : QCoreApplication::translate("main", "No se pudo abrir el publicador del puerto %1").arg(port),
            QCoreApplication::translate("main", "Compruebe si otra instancia está abierta y revise el registro."));
        return publisher;
    };
    auto* topic = startTopic(config.topicPort(), DataTopic::Format::LegacyCsv);
    auto* topicV1 = startTopic(config.topicV1Port(), DataTopic::Format::JsonV1);
    auto* manager = new SensorManager(bus, &a);
    manager->setSerialDefaults(config.serialPort(), config.serialBaud());
    manager->setQualityRules(QualityRules::fromConfig(config));   // Etapa 3: reglas por perfil
    manager->setSessionOperator(config.sessionOperator());
    manager->setCommandsEnabled(config.commandsEnabled());
    windows->setSensorManager(manager);
    manager->start();   // hilo de adquisición propio (ARQ-01)
    auto* video = new VideoSubsystem(&a);
    video->setPorts(config.videoPorts());
    video->setFfmpegPath(config.ffmpegPath());
    video->setBindAddress(config.videoBind());
    windows->setVideoSubsystem(video);
    windows->setMobileServer(new MobileServer(&a));   // apagado hasta que se pida
    return {topic, topicV1};
}

// Lanzar un visor desde la ventana principal (módulo Visores): el mismo spec que
// desde la ventana de inicio. Devuelve el motivo si no se pudo.
// Visor «Mapa 3D y ángulo de ataque» (2026-12-05): arranca antes el servidor del
// mapa sin ventana (salvo map.url) y le pasa al visor su dirección; si no hay
// mapa, el visor se abre igual y lo explica. Devuelve el motivo si no se abrió.
QString arrancarVisor(const QString& exe, const AppConfig& config, const QString& host, quint16 puerto,
                      quint16 puertoV1,
                      ProcessSupervisor* procesos)
{
    ExternalViewers::ViewerLaunch plan = ExternalViewers::planViewerLaunch(config, host, puerto, DataPaths::logsDir());
    if (plan.startMapServer) {
        const auto state = procesos->state(QStringLiteral("mapa"));
        if (state == ProcessSupervisor::Starting || state == ProcessSupervisor::Running
            || state == ProcessSupervisor::Restarting) {
            const QString port = procesos->environmentValue(QStringLiteral("mapa"), QStringLiteral("FRECCIA_FLASK_PORT"));
            plan.mapUrl = QStringLiteral("http://127.0.0.1:%1/").arg(port);
        } else if (!procesos->start(plan.mapServer)) {
            plan.mapProblem = QCoreApplication::translate("main", "No se pudo arrancar el servidor del mapa: ") + procesos->lastError("mapa");
            plan.mapUrl.clear();
        }
    }
    return procesos->start(ExternalViewers::legacyViewerSpec(exe, host, puerto, DataPaths::logsDir(), plan.mapUrl,
                                                             plan.mapProblem, puertoV1))
               ? QString() : procesos->lastError(QStringLiteral("visor"));
}

QString lanzarVisor(const QString& nombre, const AppConfig& config, const Servicios& servicios, ProcessSupervisor* procesos)
{
    const QString host = ExternalViewers::clientHost(config.topicBind());
    const quint16 puerto = servicios.topic->serverPort();
    if (nombre == QLatin1String("visor")) {
        const QString exe = ExternalViewers::findLegacyViewer(config);
        if (exe.isEmpty())
            return QCoreApplication::translate("main", "No se encontró el visor XAE_003_Visor (clave viewer.path o variable BUHO_VIEWER_PATH).");
        return arrancarVisor(exe, config, host, puerto, servicios.topicV1->serverPort(), procesos);
    }
    // Solo el servidor del mapa (módulo Visores): sin ventana, lo muestra el visor.
    const ExternalViewers::OfflineMap mapa = ExternalViewers::findOfflineMap(config);
    if (!mapa.problem.isEmpty())
        return mapa.problem;
    return procesos->start(ExternalViewers::offlineMapSpec(mapa, host, puerto, ExternalViewers::findMbtiles(config), DataPaths::logsDir(),
                                                           0, 0, /*headless=*/true))
               ? QString() : procesos->lastError(nombre);
}

// Los visores se lanzan cuando la telemetría ya escucha y reciben su dirección y
// su puerto reales. Devuelve cuántos se arrancaron.
int lanzarVisores(const InicioWindow::Seleccion& sel, const AppConfig& config, const Servicios& servicios,
                  ProcessSupervisor* procesos)
{
    const QString host = ExternalViewers::clientHost(config.topicBind());
    // El servidor del mapa no cuenta: existe para el visor y se detiene con él.
    if (!sel.visor.isEmpty() && arrancarVisor(sel.visor, config, host, servicios.topic->serverPort(),
                                             servicios.topicV1->serverPort(), procesos).isEmpty())
        return 1;
    return 0;
}

void abrirVistas(const InicioWindow::Seleccion& sel, const AppConfig& config, WindowManager* windows,
                 ProcessSupervisor* procesos, const Servicios& servicios)
{
    if (config.shellEnabled()) {
        // Ventana principal (ui.shell, Etapa 4): módulos, cabecera y barra de estado.
        auto* shell = new MainShell(windows, procesos);
        const DataTopic* topic = servicios.topic;
        const DataTopic* topicV1 = servicios.topicV1;
        shell->setTopicClientCounter([topic, topicV1] { return topic->clientCount() + topicV1->clientCount(); });
        shell->setViewerStarter([&config, servicios, procesos](const QString& nombre) {
            return lanzarVisor(nombre, config, servicios, procesos);
        });
        if (sel.abrirVuelo)
            shell->showView(WindowManager::View::Flight);
        if (sel.abrir3D)
            shell->showView(WindowManager::View::Graphs3D);
        if (sel.abrir2D)
            shell->showView(WindowManager::View::Dashboard2D);
        shell->resize(1280, 760);
        shell->show();
        return;
    }
    if (sel.abrir2D)
        windows->openView(WindowManager::View::Dashboard2D);
    if (sel.abrir3D)
        windows->openView(WindowManager::View::Graphs3D);
    if (sel.abrirVuelo)
        windows->openView(WindowManager::View::Flight);
}

// "Solo mapa" (UI-03): no queda ninguna ventana Qt abierta y antes la aplicación
// se cerraba, dejando el visor sin datos. Ahora sigue adquiriendo y publicando, y
// termina cuando se cierran todos los visores externos (o agotan sus reinicios).
void salirConLosVisores(QApplication& a, ProcessSupervisor* procesos, int externos)
{
    QApplication::setQuitOnLastWindowClosed(false);
    if (externos == 0) {
        QTimer::singleShot(0, &a, &QCoreApplication::quit);
        return;
    }
    auto pendientes = std::make_shared<int>(externos);
    QObject::connect(procesos, &ProcessSupervisor::finished, &a, [pendientes, &a](const QString&, int, bool) {
        if (--*pendientes == 0)
            a.quit();
    });
}

} // namespace

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    // Nombre usado por QStandardPaths: los datos van a %LOCALAPPDATA%\BUHO_CURRU
    // (o a BUHO_DATA_DIR), no a rutas relativas al directorio de trabajo (ARQ-04).
    QCoreApplication::setApplicationName("BUHO_CURRU");
    QCoreApplication::setApplicationVersion(QStringLiteral(BUHO_VERSION));
#ifdef Q_OS_WIN
    // COM-07/10/12: visor, mapa, node y ffmpeg mueren con la aplicación.
    QString jobError;
    if (!ProcessSupervisor::installKillOnCloseJob(&jobError))
        qWarning().noquote() << "Sin Job Object; los procesos externos podrían sobrevivir a un cierre forzado:"
                             << jobError;
#endif

    // Vive hasta que main() termina, después del bucle de eventos y del cierre
    // ordenado (aboutToQuit); los destructores posteriores ya no la usan.
    QStringList avisosConfig;
    QString autodiagnostico;
    AppConfig config = cargarConfiguracion(avisosConfig, &autodiagnostico);
    // UI-11: idioma de la interfaz, y botones y diálogos de Qt en ese idioma.
    if (!UiLanguage::install(a, config.uiLanguage()))
        qWarning("No se encontró la traducción de la interfaz o la de Qt al español (qtbase_es.qm)");
    DataPaths::setRootDir(config.dataDir());
    if (!autodiagnostico.isEmpty()) {
        const auto resultado = DeploymentCheck::run(config);
        if (!DeploymentCheck::writeReport(resultado, autodiagnostico))
            return 2;
        return DeploymentCheck::passed(resultado) ? 0 : 1;
    }

    // TC-DIST-07: registro de la aplicación en <datos>/logs/buho.log (5 × 10 MB).
    AppLog registro(DataPaths::logsDir() + "/buho.log");
    qInfo().noquote() << "XAE_003_Telemetry" << QCoreApplication::applicationVersion() << "iniciada; datos en"
                      << DataPaths::dataRoot();
    QObject::connect(&a, &QCoreApplication::aboutToQuit, [] { qInfo("Cierre ordenado de la aplicación"); });

    auto* windows = new WindowManager(&a);
    windows->setConfig(&config);
    // Etapa 4 (UI-09): tema de la configuración (ui.theme), claro u oscuro.
    windows->setThemeMode(Theme::modeFromName(config.uiTheme()));
    for (const QString& aviso : std::as_const(avisosConfig))
        windows->notifications()->post(Theme::Level::Warn, QCoreApplication::translate("main", "Configuración"), aviso,
                                       QCoreApplication::translate("main", "Corrija el archivo de configuración; se usa el valor anterior"));
    ProcessSupervisor* procesos = crearSupervisor(a, windows);
    // TC-DIST-08: sesiones que quedaron abiertas por un cierre inesperado.
    const QStringList sinCerrar = SessionTools::unclosedSessions(DataPaths::sessionsDir());
    if (!sinCerrar.isEmpty()) {
        QStringList nombres;
        for (const QString& s : sinCerrar)
            nombres << QFileInfo(s).fileName();
        windows->notifications()->post(Theme::Level::Warn, QCoreApplication::translate("main", "Sesiones"),
                                       QCoreApplication::translate("main", "%1 sesión(es) no se cerraron (cierre inesperado): %2")
                                           .arg(sinCerrar.size())
                                           .arg(nombres.join(", ")),
                                       QCoreApplication::translate("main", "Sus datos están en disco. En Sesiones, «Recuperar» crea una copia cerrada desde raw.log"));
    }

    InicioWindow inicio(windows);
    inicio.show();   // tamaño del contenido (antes resize(300, 150), que la recortaba)

    QObject::connect(&inicio, &InicioWindow::iniciar, [&](const InicioWindow::Seleccion& sel) {
        const Servicios servicios = iniciarServicios(a, config, windows);
        const int externos = lanzarVisores(sel, config, servicios, procesos);
        if (sel.abrir2D || sel.abrir3D || sel.abrirVuelo)
            abrirVistas(sel, config, windows, procesos, servicios);
        else
            salirConLosVisores(a, procesos, externos);
    });

    return a.exec();
}
