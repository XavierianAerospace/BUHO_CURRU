#ifndef EXTERNALVIEWERS_H
#define EXTERNALVIEWERS_H

#include "infrastructure/process/ProcessSupervisor.h"

#include <QString>

class AppConfig;

// Visores externos que lanza la aplicación (Etapa 2, ADR-0005/0007; ARQ-03, COM-10).
//
//   - visor heredado FRECCIA_XAE (Leaflet + actitud), como hasta ahora;
//   - mapa offline Cesium (Source_Files/PyWindow/main.py: Flask + pywebview +
//     TileServer-GL). Antes solo se abría a mano desde una terminal (ARQ-03).
//
// Aquí se localizan y se prepara su lanzamiento; los arranca y detiene
// ProcessSupervisor desde la raíz de composición (main.cpp). Funciones puras de
// la configuración: se prueban sin lanzar nada.
namespace ExternalViewers {

// FRECCIA_XAE: viewer.path (o BUHO_VIEWER_PATH), junto al ejecutable,
// Source_Py/dist (también relativo al directorio de trabajo) y el árbol de
// fuentes. Vacío si no se encuentra.
QString findLegacyViewer(const AppConfig& config);

// Cómo lanzar el mapa offline (o por qué no se puede).
struct OfflineMap {
    QString python;    // intérprete (map.python o "python" del PATH)
    QString script;    // main.py (map.script, junto al ejecutable o en las fuentes)
    QString problem;   // motivo si no se puede lanzar (vacío = listo)
};
OfflineMap findOfflineMap(const AppConfig& config);

// Dirección a la que conectan los visores: la de escucha, salvo que sea "todas
// las interfaces" (0.0.0.0, ::), en cuyo caso 127.0.0.1.
QString clientHost(const QString& bindAddress);

// Puerto TCP libre en 127.0.0.1 en este momento (lo elige el sistema). Para los
// servidores internos del mapa (ADR-0007: puertos dinámicos).
quint16 freeLocalPort();

ProcessSupervisor::Spec legacyViewerSpec(const QString& program, const QString& host, quint16 topicPort,
                                         const QString& logsDir);
// flaskPort/tilePort: 0 = elegir uno libre.
ProcessSupervisor::Spec offlineMapSpec(const OfflineMap& map, const QString& host, quint16 topicPort,
                                       const QString& mbtiles, const QString& logsDir,
                                       quint16 flaskPort = 0, quint16 tilePort = 0);

} // namespace ExternalViewers

#endif // EXTERNALVIEWERS_H
