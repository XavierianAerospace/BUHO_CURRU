#ifndef EXTERNALVIEWERS_H
#define EXTERNALVIEWERS_H

#include "infrastructure/process/ProcessSupervisor.h"

#include <QString>

class AppConfig;

// Visores externos que lanza la aplicación (Etapa 2, ADR-0005/0007; ARQ-03, COM-10).
//
//   - visor XAE_003_Visor (antes FRECCIA_XAE): mapa 3D Cesium (2/3 de la ventana) y ángulo de ataque /
//     actitud (1/3), como decidió el equipo el 2026-12-05. Sin mapa 2D ni cámaras
//     (las cámaras están en «Trayectoria 3D y cámaras»);
//   - servidor del mapa 3D (Source_Files/PyWindow/main.py --headless: Flask +
//     TileServer-GL, sin ventana), que sirve la página que muestra el visor.
//
// Aquí se localizan y se prepara su lanzamiento; los arranca y detiene
// ProcessSupervisor desde la raíz de composición (main.cpp). Funciones puras de
// la configuración: se prueban sin lanzar nada.
namespace ExternalViewers {

// XAE_003_Visor (o FRECCIA_XAE, su nombre anterior): viewer.path (o BUHO_VIEWER_PATH), junto al ejecutable,
// Source_Py/dist (también relativo al directorio de trabajo) y el árbol de
// fuentes. Vacío si no se encuentra.
QString findLegacyViewer(const AppConfig& config);

// Cómo lanzar el mapa offline (o por qué no se puede).
struct OfflineMap {
    QString executable;  // servidor autónomo del paquete de Windows
    QString python;    // intérprete (map.python o "python" del PATH)
    QString script;    // main.py (map.script, junto al ejecutable o en las fuentes)
    QString problem;   // motivo si no se puede lanzar (vacío = listo)
};
OfflineMap findOfflineMap(const AppConfig& config);

// Archivo .mbtiles del mapa: map.mbtiles si está configurado; si no, el del
// Escritorio, donde el equipo guarda el archivo (decenas de GB): primero el
// nombre por defecto y, si no está, el primer *.mbtiles. desktopDir vacío = el
// Escritorio real del usuario (también si Windows lo redirige, p. ej. a
// OneDrive). Vacío si no hay ninguno: el servidor del mapa busca en su maps/.
QString findMbtiles(const AppConfig& config, const QString& desktopDir = QString());
inline constexpr const char* kDefaultMbtilesName = "maptiler-osm-2020-02-10-v3.11-planet.mbtiles";

// Dirección a la que conectan los visores: la de escucha, salvo que sea "todas
// las interfaces" (0.0.0.0, ::), en cuyo caso 127.0.0.1.
QString clientHost(const QString& bindAddress);

// Puerto TCP libre en 127.0.0.1 en este momento (lo elige el sistema). Para los
// servidores internos del mapa (ADR-0007: puertos dinámicos).
quint16 freeLocalPort();

// mapUrl: página del mapa 3D (BUHO_MAP_URL); mapProblem: por qué no hay mapa
// (BUHO_MAP_PROBLEM, el visor lo muestra en su lugar).
ProcessSupervisor::Spec legacyViewerSpec(const QString& program, const QString& host, quint16 topicPort,
                                         const QString& logsDir, const QString& mapUrl = QString(),
                                         const QString& mapProblem = QString(), quint16 topicV1Port = 0);
// flaskPort/tilePort: 0 = elegir uno libre. headless: sin ventana pywebview (el
// mapa lo muestra el visor).
ProcessSupervisor::Spec offlineMapSpec(const OfflineMap& map, const QString& host, quint16 topicPort,
                                       const QString& mbtiles, const QString& logsDir,
                                       quint16 flaskPort = 0, quint16 tilePort = 0, bool headless = false);

// Cómo abrir el visor con su mapa 3D: con map.url, ese servidor; si no, el
// servidor del mapa sin ventana en puertos libres; si tampoco se puede, el visor
// se abre igual y explica por qué no hay mapa.
struct ViewerLaunch {
    bool startMapServer = false;
    ProcessSupervisor::Spec mapServer;   // válido si startMapServer
    QString mapUrl;                      // vacío: sin mapa
    QString mapProblem;
};
ViewerLaunch planViewerLaunch(const AppConfig& config, const QString& host, quint16 topicPort,
                              const QString& logsDir);

} // namespace ExternalViewers

#endif // EXTERNALVIEWERS_H
