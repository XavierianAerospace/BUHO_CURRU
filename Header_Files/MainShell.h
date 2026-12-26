#ifndef MAINSHELL_H
#define MAINSHELL_H

#include "WindowManager.h"

#include <QHash>
#include <QMainWindow>
#include <QVector>

#include <functional>

class AlertBanner;
class ProcessSupervisor;
class QAction;
class QButtonGroup;
class QLabel;
class QStackedWidget;
class FitScrollArea;
class QToolButton;

// Ventana principal (Etapa 2: «shell» con las vistas en pestañas; Etapa 4:
// navegación por módulos, Documento 8 §4).
//
// Opcional con ui.shell (por defecto no) hasta la prueba con operadores.
//   - Cabecera: grabación (botón con su tiempo), tiempo de sesión o archivo en
//     reproducción, tema claro/oscuro y acceso a los avisos.
//   - Franja de avisos del centro de notificaciones (UI-02).
//   - Navegación lateral con 8 módulos (Ctrl+1…8): Operación (gráficas 2D),
//     Trayectoria y cámaras (vista 3D), Actitud, Visores y mapa, Sesiones,
//     Configuración, Diagnóstico y Modo vuelo. Las vistas se crean al abrirlas.
//   - Menús Archivo, Adquisición, Ver y Ayuda con los atajos del Documento 8 §6.
//   - Barra de estado con métricas reales; cada segmento abre Diagnóstico y el
//     de recepción la pausa o la reanuda.
// Toda función queda a uno o dos clics (UI-07); tst_main_shell lo comprueba con
// la tabla de equivalencias del Documento 8 §5.6.
class MainShell : public QMainWindow {
    Q_OBJECT

public:
    enum class Module { Operation, Trajectory, Attitude, Viewers, Sessions, Settings, Diagnostics, Flight };

    MainShell(WindowManager* windows, ProcessSupervisor* processes, QWidget* parent = nullptr);

    // Crea la vista si hace falta y la muestra (Etapa 2: WindowManager::openView).
    void showView(WindowManager::View view);
    void showModule(Module module);
    Module currentModule() const;
    // Vistas de las ventanas clásicas ya creadas dentro de la ventana (2D, 3D).
    int viewCount() const;
    QWidget* modulePage(Module module) const;   // nullptr si aún no se creó

    // Texto de la barra de estado (diagnóstico y pruebas).
    QString statusText() const;
    QString headerText() const;

    // Acciones de los menús, con su texto y atajo (pruebas de equivalencias).
    QList<QAction*> menuActions() const;
    QToolButton* navButton(Module module) const;

    // Lanzar un visor externo («visor» o «mapa»); devuelve el motivo si no se pudo.
    // Lo inyecta la raíz de composición, que conoce la dirección de la telemetría.
    using ViewerStarter = std::function<QString(const QString& name)>;
    void setViewerStarter(ViewerStarter starter);
    // Clientes conectados a la telemetría TCP (barra de estado y Diagnóstico).
    void setTopicClientCounter(std::function<int()> counter);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    QWidget* buildHeader();
    QWidget* buildNavRail();
    void buildMenus();
    void buildStatusBar();
    QWidget* ensurePage(Module module);
    void refreshStatus();
    void refreshHeader();
    QAction* addMenuAction(QMenu* menu, const QString& text, const QString& keys, std::function<void()> fn);

    WindowManager* m_wm = nullptr;
    ProcessSupervisor* m_processes = nullptr;
    QStackedWidget* m_stack = nullptr;
    QButtonGroup* m_navGroup = nullptr;
    QVector<QToolButton*> m_navButtons;
    QHash<int, FitScrollArea*> m_pages;
    AlertBanner* m_banner = nullptr;
    ViewerStarter m_viewerStarter;
    std::function<int()> m_clientCounter;

    // Cabecera
    QToolButton* m_recButton = nullptr;
    QLabel* m_sessionLabel = nullptr;
    QToolButton* m_themeButton = nullptr;
    QToolButton* m_alertsButton = nullptr;

    // Barra de estado
    QToolButton* m_serialSegment = nullptr;
    QToolButton* m_rxSegment = nullptr;
    QToolButton* m_recSegment = nullptr;
    QToolButton* m_viewersSegment = nullptr;
    QToolButton* m_tcpSegment = nullptr;
    QHash<QString, int> m_processStates;
    int m_framesThisSecond = 0;
    int m_rateHz = 0;
    qint64 m_lastSampleMs = -1;

    QList<QAction*> m_actions;
    QAction* m_recordAction = nullptr;
    QAction* m_receiveAction = nullptr;
    QAction* m_lightThemeAction = nullptr;
};

#endif // MAINSHELL_H
