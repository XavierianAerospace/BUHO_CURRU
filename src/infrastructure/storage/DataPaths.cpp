#include "infrastructure/storage/DataPaths.h"

#include <QDir>
#include <QStandardPaths>

namespace DataPaths {

QString dataRoot()
{
    const QString fromEnv = qEnvironmentVariable("BUHO_DATA_DIR");
    if (!fromEnv.isEmpty())
        return QDir::cleanPath(QDir(fromEnv).absolutePath());
    const QString standard = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return standard.isEmpty() ? QDir::homePath() + "/BUHO_CURRU" : standard;
}

QString sessionsDir() { return dataRoot() + "/sessions"; }

QString recordingsDir() { return dataRoot() + "/recordings"; }

QString errorLogPath() { return dataRoot() + "/errores_sensores.csv"; }

} // namespace DataPaths
