#ifndef DATAPATHS_H
#define DATAPATHS_H

#include <QString>

// Ubicación de los datos de la aplicación (Etapa 1, ARQ-04).
//
// Antes todo se escribía en rutas relativas al directorio de trabajo
// ("../data", "../Source_Py"). Ahora:
//   - variable de entorno BUHO_DATA_DIR, si está definida;
//   - si no, QStandardPaths::AppLocalDataLocation
//     (Windows: %LOCALAPPDATA%\BUHO_CURRU).
namespace DataPaths {

QString dataRoot();
QString sessionsDir();      // <raíz>/sessions/<inicio UTC>/{raw.log, samples.csv}
QString recordingsDir();    // <raíz>/recordings/rec_<inicio UTC>.csv
QString errorLogPath();     // <raíz>/errores_sensores.csv (acumulativo, como antes)

} // namespace DataPaths

#endif // DATAPATHS_H
