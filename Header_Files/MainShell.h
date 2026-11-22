#ifndef MAINSHELL_H
#define MAINSHELL_H

#include "WindowManager.h"

#include <QHash>
#include <QMainWindow>

class ProcessSupervisor;
class QLabel;
class QTabWidget;

// Ventana principal (Etapa 2, plan: «shell QMainWindow que aloja las vistas
// actuales sin rediseño visual»).
//
// Opcional: solo con la clave ui.shell de la configuración (por defecto no). Aloja
// las vistas 2D y 3D como pestañas, sin cambiarlas, y añade una barra de estado
// con el enlace serie, el cronómetro, la grabación, la recepción y los visores
// externos. El rediseño de la interfaz es de la Etapa 4.
class MainShell : public QMainWindow {
    Q_OBJECT

public:
    MainShell(WindowManager* windows, ProcessSupervisor* processes, QWidget* parent = nullptr);

    // Crea la vista si hace falta y la muestra en su pestaña.
    void showView(WindowManager::View view);
    int viewCount() const;

    // Texto de la barra de estado (diagnóstico y pruebas).
    QString statusText() const;

private:
    void watchLink();
    QLabel* addStatus(const QString& initial);

    WindowManager* m_wm = nullptr;
    QTabWidget* m_tabs = nullptr;
    QLabel* m_link = nullptr;
    QLabel* m_session = nullptr;
    QLabel* m_recording = nullptr;
    QLabel* m_reception = nullptr;
    QLabel* m_external = nullptr;
    QHash<QString, QString> m_processStates;
};

#endif // MAINSHELL_H
