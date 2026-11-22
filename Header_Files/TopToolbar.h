#ifndef TOPTOOLBAR_H
#define TOPTOOLBAR_H

#include <QWidget>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>
#include <QAction>
#include <QTime>

class WindowManager;

class TopToolbar : public QWidget {
    Q_OBJECT

public:
    // Etapa 2: recibe el coordinador de la aplicación (antes WindowManager::instance()).
    explicit TopToolbar(WindowManager* windows, QWidget* parent = nullptr);

private slots:
    void updateRecordingStatus(bool recording);
    void updateTimerLabel(const QString& tiempo);
    void updateReceptionStatus(bool enabled);
    void updateModoArchivo(bool enabled, const QString& fileName);

    void onBtnRecordClicked();
    void onBtnStopClicked();
    void onBtnVerAntiguosClicked();
    void onBtnResetClicked();
    void onAction2DTriggered();
    void onAction3DTriggered();
    void onActionConfigComTriggered();
    void onActionCerrarTriggered();

private:
    WindowManager* m_wm = nullptr;
    void setupUI();
    void setupConnections();
    void actualizarEstilosMenu();

    QPushButton* btnRecord;
    QPushButton* btnStop;
    QPushButton* btnVerAntiguos;
    // Reproducción (REN-06): solo visibles en modo archivo.
    QComboBox* comboVelocidad;
    double m_replaySeconds = 0.0;
    QPushButton* btnPausa;
    void updateReplayProgress(qint64 rows, double seconds, int percent, bool finished);
    QLabel* labelTiempo;
    QPushButton* btnRxOn;
    QPushButton* btnRxOff;
    QPushButton* btnReset;
    QPushButton* btnMenu;

    QAction* action2D;
    QAction* action3D;
    QAction* actionConfigCom;
    QAction* actionCalibrarAcc;
    QAction* actionCalibrarGyro;

    bool m_pantalla1Activa = true;
};

#endif // TOPTOOLBAR_H
