#ifndef TOPTOOLBAR_H
#define TOPTOOLBAR_H

#include <QAction>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QTime>
#include <QWidget>

class AlertBanner;
class WindowManager;

// Barra superior de las ventanas clásicas (2D y 3D).
//
// Etapa 4: estilos del tema (variantes primario/peligro/fantasma), textos en
// español (UI-11), la pantalla actual marcada en el menú en lugar de
// deshabilitada y pintada de verde (UI-07), calibraciones ocultas hasta que
// existan (ui.showCalibration), atajos (Ctrl+R, Ctrl+O, F5, Ctrl+Q) y la franja
// de avisos del centro de notificaciones (UI-02). Las órdenes son las de
// AppCommands, las mismas que usa la ventana principal.
class TopToolbar : public QWidget {
    Q_OBJECT

public:
    // Etapa 2: recibe el coordinador de la aplicación (antes WindowManager::instance()).
    explicit TopToolbar(WindowManager* windows, QWidget* parent = nullptr);

    QAction* calibrationAccAction() const { return actionCalibrarAcc; }
    QList<QAction*> shortcutActions() const { return m_shortcuts; }

private slots:
    void updateRecordingStatus(bool recording);
    void updateTimerLabel(const QString& tiempo);
    void updateReceptionStatus(bool enabled);
    void updateModoArchivo(bool enabled, const QString& fileName);

private:
    void setupUI();
    void setupConnections();
    void setupShortcuts();
    void actualizarEstilosMenu();
    void updateReplayProgress(qint64 rows, double seconds, int percent, bool finished);

    WindowManager* m_wm = nullptr;

    QPushButton* btnRecord = nullptr;
    QPushButton* btnStop = nullptr;
    QPushButton* btnVerAntiguos = nullptr;
    // Reproducción (REN-06): solo visibles en modo archivo.
    QComboBox* comboVelocidad = nullptr;
    QPushButton* btnPausa = nullptr;
    double m_replaySeconds = 0.0;
    QLabel* labelTiempo = nullptr;
    QPushButton* btnRxOn = nullptr;
    QPushButton* btnRxOff = nullptr;
    QPushButton* btnReset = nullptr;
    QPushButton* btnMenu = nullptr;
    AlertBanner* m_banner = nullptr;

    QAction* action2D = nullptr;
    QAction* action3D = nullptr;
    QAction* actionFlight = nullptr;
    QAction* actionPing = nullptr;
    QAction* actionConfigCom = nullptr;
    QAction* actionCalibrarAcc = nullptr;
    QAction* actionCalibrarGyro = nullptr;
    QAction* actionSalir = nullptr;
    QList<QAction*> m_shortcuts;

    int m_current = 0;   // ventana en la que está: 0 gráficas, 1 trayectoria, 2 modo vuelo
};

#endif // TOPTOOLBAR_H
