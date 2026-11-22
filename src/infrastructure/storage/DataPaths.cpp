#include "infrastructure/storage/DataPaths.h"

#include <QDir>
#include <QStandardPaths>

namespace DataPaths {

namespace {
QString g_rootDir;   // se fija una vez, antes de que exista el hilo de adquisición
}

void setRootDir(const QString& dir)
{
    g_rootDir = dir.trimmed().isEmpty() ? QString() : QDir::cleanPath(QDir(dir.trimmed()).absolutePath());
}

QString dataRoot()
{
    if (!g_rootDir.isEmpty())
        return g_rootDir;
    const QString fromEnv = qEnvironmentVariable("BUHO_DATA_DIR");
    if (!fromEnv.isEmpty())
        return QDir::cleanPath(QDir(fromEnv).absolutePath());
    const QString standard = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return standard.isEmpty() ? QDir::homePath() + "/BUHO_CURRU" : standard;
}

QString sessionsDir() { return dataRoot() + "/sessions"; }

QString recordingsDir() { return dataRoot() + "/recordings"; }

QString errorLogPath() { return dataRoot() + "/errores_sensores.csv"; }

QString logsDir() { return dataRoot() + "/logs"; }

} // namespace DataPaths
