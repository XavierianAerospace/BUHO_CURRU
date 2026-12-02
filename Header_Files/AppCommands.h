#ifndef APPCOMMANDS_H
#define APPCOMMANDS_H

#include <QString>

class QWidget;
class WindowManager;

// Órdenes de la aplicación (Etapa 4): las usan la barra superior de las
// ventanas clásicas y la ventana principal (menús, cabecera, atajos y módulos),
// para que la lógica exista una sola vez. Las confirmaciones pasan por
// WindowManager::confirm (inyectable en las pruebas) y los fallos van al centro
// de notificaciones en lugar de a un diálogo bloqueante (UI-02).
namespace AppCommands {

// «Ver antiguos» / Sesiones → Reproducir: elige un archivo y lo reproduce.
bool openReplay(QWidget* parent, WindowManager* wm);
// Reproduce `file` y entra en modo archivo. Si no se puede leer, lo notifica y
// no cambia nada (UI-04).
bool openReplayFile(WindowManager* wm, const QString& file);
// «Reiniciar» / Nueva sesión: con confirmación (UI-10); sale del modo archivo.
bool newSession(QWidget* parent, WindowManager* wm);
// Grabar / Detener (Ctrl+R). En modo archivo no se graba.
void toggleRecording(WindowManager* wm);
// Recibir datos / No recibir (F5). En modo archivo no aplica.
void toggleReception(WindowManager* wm);
// Salir (Ctrl+Q): pide confirmación solo si hay una grabación en curso
// (Documento 8 §5.6). Devuelve true si se sale.
bool quit(QWidget* parent, WindowManager* wm);

} // namespace AppCommands

#endif // APPCOMMANDS_H
