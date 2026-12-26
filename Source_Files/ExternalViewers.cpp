#include "ExternalViewers.h"
#include "core/config/AppConfig.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QHostAddress>
#include <QStandardPaths>
#include <QTcpServer>

#include <memory>
#include <vector>

namespace ExternalViewers {

QString findLegacyViewer(const AppConfig& config)
{
    // Desde el 2026-12-06 el visor se llama XAE_003_Visor; se sigue
    // buscando con su nombre anterior, FRECCIA_XAE (instalaciones y
    // compilaciones de Source_Py anteriores).
#ifdef Q_OS_WIN
    const QString ext = QStringLiteral(".exe");
#else
    const QString ext;
#endif
    const QDir appDir(QCoreApplication::applicationDirPath());
    QStringList candidatos;
    if (!config.viewerPath().isEmpty())
        candidatos << config.viewerPath();
    for (const QString& base : {QStringLiteral("XAE_003_Visor"), QStringLiteral("FRECCIA_XAE")}) {
        const QString nombre = base + ext;
        candidatos << appDir.filePath(nombre)
                   << appDir.filePath("viewers/" + base + "/" + nombre)   // paquete de la Etapa 6 (onedir)
                   << appDir.filePath(QCoreApplication::translate("ExternalViewers", "Source_Py/dist/") + nombre)
                   << QDir::current().filePath(QCoreApplication::translate("ExternalViewers", "Source_Py/dist/") + nombre);
#ifdef BUHO_SOURCE_DIR
        candidatos << QStringLiteral(BUHO_SOURCE_DIR "/Source_Py/dist/") + nombre;
#endif
    }
    for (const QString& c : std::as_const(candidatos)) {
        if (QFileInfo(c).isFile())
            return QFileInfo(c).absoluteFilePath();
    }
    qDebug() << "[ERROR] No se encontró el visor. Rutas probadas:" << candidatos;
    return {};
}

OfflineMap findOfflineMap(const AppConfig& config)
{
    OfflineMap map;
    const QString python = config.mapPython();
#ifdef Q_OS_WIN
    const QString packaged = QDir(QCoreApplication::applicationDirPath())
                                 .filePath(QStringLiteral("PyWindow/XAE_003_Map.exe"));
    if (python.isEmpty() && config.mapScript().isEmpty() && QFileInfo(packaged).isFile()) {
        map.executable = packaged;
        return map;
    }
#endif
    if (python.isEmpty())
        map.python = QStandardPaths::findExecutable(QStringLiteral("python"));
    else if (QFileInfo(python).isFile())
        map.python = QFileInfo(python).absoluteFilePath();
    else
        map.python = QStandardPaths::findExecutable(python);

    QStringList scripts;
    if (!config.mapScript().isEmpty())
        scripts << config.mapScript();
    scripts << QDir(QCoreApplication::applicationDirPath()).filePath("PyWindow/main.py");
#ifdef BUHO_SOURCE_DIR
    scripts << QStringLiteral(BUHO_SOURCE_DIR "/Source_Files/PyWindow/main.py");
#endif
    for (const QString& s : std::as_const(scripts)) {
        if (QFileInfo(s).isFile()) {
            map.script = QFileInfo(s).absoluteFilePath();
            break;
        }
    }

    if (QDir::fromNativeSeparators(map.python).contains(QStringLiteral("/WindowsApps/"), Qt::CaseInsensitive))
        qWarning().noquote() << "Mapa offline: el Python de Microsoft Store lanza a sus hijos (TileServer-GL) "
                                "fuera del Job Object de la aplicación. Al detener el mapa se terminan igual; "
                                "si la aplicación se cerrara de forma anómala podrían quedar vivos. Para evitarlo, "
                                "use un Python de python.org (clave map.python):" << map.python;

    if (map.python.isEmpty())
        map.problem = QCoreApplication::translate("ExternalViewers", "No se encontró Python (%1). Instálelo o indique su ruta en la clave "
                                     "map.python de la configuración.")
                          .arg(python.isEmpty() ? QCoreApplication::translate("ExternalViewers", "python en el PATH") : python);
    else if (map.script.isEmpty())
        map.problem = QCoreApplication::translate("ExternalViewers", "No se encontró el mapa offline (PyWindow/main.py). Rutas probadas: %1. "
                                     "Indique su ruta en la clave map.script de la configuración.")
                          .arg(scripts.join(QStringLiteral("; ")));
    return map;
}

QString findMbtiles(const AppConfig& config, const QString& desktopDir)
{
    if (!config.mapMbtiles().isEmpty())
        return config.mapMbtiles();
    const QDir desktop(desktopDir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)
                                            : desktopDir);
    const QString preferred = desktop.filePath(QString::fromLatin1(kDefaultMbtilesName));
    if (QFileInfo(preferred).isFile())
        return QDir::toNativeSeparators(preferred);
    const QStringList found = desktop.entryList({QStringLiteral("*.mbtiles")}, QDir::Files, QDir::Name);
    return found.isEmpty() ? QString() : QDir::toNativeSeparators(desktop.filePath(found.first()));
}

QString clientHost(const QString& bindAddress)
{
    const QHostAddress address(bindAddress.trimmed());
    if (address.isNull() || address == QHostAddress(QHostAddress::AnyIPv4)
        || address == QHostAddress(QHostAddress::AnyIPv6) || address == QHostAddress(QHostAddress::Any))
        return QStringLiteral("127.0.0.1");
    return address.toString();
}

namespace {

// `count` puertos distintos, reservados a la vez y liberados al devolverlos.
QList<quint16> freeLocalPorts(int count)
{
    std::vector<std::unique_ptr<QTcpServer>> servers;
    QList<quint16> ports;
    for (int i = 0; i < count; ++i) {
        auto server = std::make_unique<QTcpServer>();
        ports << (server->listen(QHostAddress::LocalHost, 0) ? server->serverPort() : quint16(0));
        servers.push_back(std::move(server));
    }
    return ports;
}

} // namespace

quint16 freeLocalPort()
{
    return freeLocalPorts(1).value(0);
}

ProcessSupervisor::Spec legacyViewerSpec(const QString& program, const QString& host, quint16 topicPort,
                                         const QString& logsDir, const QString& mapUrl, const QString& mapProblem,
                                         quint16 topicV1Port)
{
    ProcessSupervisor::Spec spec;
    spec.name = QStringLiteral("visor");
    spec.program = program;
    // client_viewer.py acepta [host] [puerto]. Se conserva el directorio de
    // trabajo de la aplicación: el visor busca su modelo STL relativo a él (ARQ-04).
    spec.arguments = {host, QString::number(topicPort)};
    spec.environment.insert(QStringLiteral("BUHO_TOPIC_PORT"), QString::number(topicPort));
    spec.environment.insert(QStringLiteral("BUHO_UI_LANGUAGE"), QLocale().language() == QLocale::English ? "en" : "es");
    if (topicV1Port)
        spec.environment.insert(QStringLiteral("BUHO_VIEWER_V1_PORT"), QString::number(topicV1Port));
    else
        spec.environment.remove(QStringLiteral("BUHO_VIEWER_V1_PORT"));
    if (!mapUrl.isEmpty())
        spec.environment.insert(QStringLiteral("BUHO_MAP_URL"), mapUrl);
    if (!mapProblem.isEmpty())
        spec.environment.insert(QStringLiteral("BUHO_MAP_PROBLEM"), mapProblem);
    spec.restart = ProcessSupervisor::RestartPolicy::OnFailure;
    spec.maxRestarts = 3;
    spec.stopGraceMs = 3000;
    spec.logFile = logsDir + QStringLiteral("/visor.log");
    spec.reportWarnings = true;
    spec.environment.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
    return spec;
}

ProcessSupervisor::Spec offlineMapSpec(const OfflineMap& map, const QString& host, quint16 topicPort,
                                       const QString& mbtiles, const QString& logsDir,
                                       quint16 flaskPort, quint16 tilePort, bool headless)
{
    const QList<quint16> free = freeLocalPorts(2);
    ProcessSupervisor::Spec spec;
    spec.name = QStringLiteral("mapa");
    spec.program = map.executable.isEmpty() ? map.python : map.executable;
    const QString entry = map.executable.isEmpty() ? map.script : map.executable;
    if (map.executable.isEmpty())
        spec.arguments = {map.script};
    if (headless)
        spec.arguments << QStringLiteral("--headless");
    spec.workingDirectory = QFileInfo(entry).absolutePath();
    QProcessEnvironment& env = spec.environment;
    env.insert(QStringLiteral("FRECCIA_TCP_HOST"), host);
    env.insert(QStringLiteral("FRECCIA_TCP_PORT"), QString::number(topicPort));
    env.insert(QStringLiteral("BUHO_TOPIC_PORT"), QString::number(topicPort));
    // Puertos internos del mapa elegidos por el sistema (ADR-0007): un servidor
    // anterior que siguiera vivo no choca con el nuevo.
    env.insert(QStringLiteral("FRECCIA_FLASK_PORT"), QString::number(flaskPort ? flaskPort : free.value(0)));
    env.insert(QStringLiteral("FRECCIA_TILESERVER_PORT"), QString::number(tilePort ? tilePort : free.value(1)));
    env.insert(QStringLiteral("FRECCIA_TILESERVER_HOST"), QStringLiteral("127.0.0.1"));
    env.insert(QStringLiteral("PYTHONUNBUFFERED"), QStringLiteral("1"));   // el registro, al momento
    env.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
    env.insert(QStringLiteral("BUHO_MAP_LOG_DIR"), logsDir);
    if (!mbtiles.isEmpty())
        env.insert(QStringLiteral("FRECCIA_MBTILES_PATH"), mbtiles);
    spec.restart = ProcessSupervisor::RestartPolicy::OnFailure;
    spec.maxRestarts = 2;
    spec.stopGraceMs = 5000;   // cierra la ventana y detiene TileServer-GL
    spec.logFile = logsDir + QStringLiteral("/mapa.log");
    spec.reportWarnings = true;
    return spec;
}

ViewerLaunch planViewerLaunch(const AppConfig& config, const QString& host, quint16 topicPort,
                              const QString& logsDir)
{
    ViewerLaunch plan;
    if (!config.mapUrl().isEmpty()) {
        plan.mapUrl = config.mapUrl();   // servidor ya en marcha (p. ej. deployment/docker)
        return plan;
    }
    const OfflineMap map = findOfflineMap(config);
    if (!map.problem.isEmpty()) {
        plan.mapProblem = map.problem;
        return plan;
    }
    const QList<quint16> ports = freeLocalPorts(2);
    if (!ports.value(0) || !ports.value(1)) {
        plan.mapProblem = QCoreApplication::translate("ExternalViewers", "No se encontraron puertos locales disponibles para el mapa.");
        return plan;
    }
    plan.startMapServer = true;
    plan.mapServer = offlineMapSpec(map, host, topicPort, findMbtiles(config), logsDir, ports.value(0), ports.value(1),
                                    /*headless=*/true);
    plan.mapUrl = QStringLiteral("http://127.0.0.1:%1/").arg(ports.value(0));
    return plan;
}

} // namespace ExternalViewers
