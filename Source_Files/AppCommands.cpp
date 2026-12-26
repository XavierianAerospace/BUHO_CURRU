#include "AppCommands.h"

#include "NotificationCenter.h"
#include "WindowManager.h"
#include "infrastructure/storage/DataPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>

namespace AppCommands {

bool openReplay(QWidget* parent, WindowManager* wm)
{
    if (!wm->sensorManager())
        return false;
    // Las sesiones están en la carpeta de datos (ARQ-04), no en "../data".
    const QString folder = DataPaths::sessionsDir();
    QDir().mkpath(folder);
    const QString file = QFileDialog::getOpenFileName(parent, QCoreApplication::translate("AppCommands", "Abrir sesión o grabación"), folder,
                                                      QCoreApplication::translate("AppCommands", "Sesiones y grabaciones (*.csv)"));
    return !file.isEmpty() && openReplayFile(wm, file);
}

bool openReplayFile(WindowManager* wm, const QString& file)
{
    SensorManager* manager = wm->sensorManager();
    if (!manager)
        return false;
    // Primero se carga; solo si funciona se entra en modo archivo. Antes un
    // archivo ilegible dejaba la recepción desactivada sin aviso (UI-04).
    if (!manager->loadFromCsv(file)) {
        wm->notifications()->post(Theme::Level::Warn, QCoreApplication::translate("AppCommands", "Reproducción"),
                                  QCoreApplication::translate("AppCommands", "No se pudo reproducir %1: %2").arg(QFileInfo(file).fileName(),
                                                                              manager->lastError()),
                                  QCoreApplication::translate("AppCommands", "Elija un samples.csv, una grabación rec_*.csv o un CSV anterior"));
        return false;
    }
    wm->setModoArchivo(true, QFileInfo(file).fileName(), QFileInfo(file).absoluteFilePath());
    return true;
}

bool newSession(QWidget* parent, WindowManager* wm)
{
    if (!wm->confirm(parent, QCoreApplication::translate("AppCommands", "Nueva sesión"),
                     QCoreApplication::translate("AppCommands", "Se borrarán las gráficas y se cerrará la sesión actual (sus archivos quedan guardados).\n"
                     "¿Desea continuar?")))
        return false;
    wm->requestReset();
    wm->setModoArchivo(false);
    return true;
}

void toggleRecording(WindowManager* wm)
{
    if (wm->isRecording())
        wm->detenerGrabacion();
    else if (!wm->modoArchivo())
        wm->iniciarGrabacion();
}

void toggleReception(WindowManager* wm)
{
    if (!wm->modoArchivo())
        wm->setReceivingEnabled(!wm->isReceivingEnabled());
}

bool quit(QWidget* parent, WindowManager* wm)
{
    if (wm->isRecording()
        && !wm->confirm(parent, QCoreApplication::translate("AppCommands", "Salir"),
                        QCoreApplication::translate("AppCommands", "Hay una grabación en curso. Si sale, se cerrará completa.\n¿Desea salir del programa?")))
        return false;
    QCoreApplication::quit();
    return true;
}

} // namespace AppCommands
