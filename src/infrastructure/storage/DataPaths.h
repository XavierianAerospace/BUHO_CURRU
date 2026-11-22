#ifndef DATAPATHS_H
#define DATAPATHS_H

#include <QString>

// Ubicación de los datos de la aplicación (Etapa 1, ARQ-04).
//
// Antes todo se escribía en rutas relativas al directorio de trabajo
// ("../data", "../Source_Py"). Ahora, por orden:
//   - la raíz fijada con setRootDir() (Etapa 2: data.dir de AppConfig, que ya
//     incluye BUHO_DATA_DIR);
//   - la variable de entorno BUHO_DATA_DIR;
//   - QStandardPaths::AppLocalDataLocation (Windows: %LOCALAPPDATA%\BUHO_CURRU).
namespace DataPaths {

// La llama la raíz de composición antes de arrancar la adquisición (vacío = sin
// raíz fija).
void setRootDir(const QString& dir);
QString dataRoot();
QString sessionsDir();      // <raíz>/sessions/<inicio UTC>/{raw.log, samples.csv}
QString recordingsDir();    // <raíz>/recordings/rec_<inicio UTC>.csv
QString errorLogPath();     // <raíz>/errores_sensores.csv (acumulativo, como antes)
QString logsDir();          // <raíz>/logs (salida de los procesos externos, Etapa 2)

} // namespace DataPaths

#endif // DATAPATHS_H
