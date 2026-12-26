#include "TopToolbar.h"
#include "AlertBanner.h"
#include "AppCommands.h"
#include "FlightView.h"
#include "Graph3DWindow.h"
#include "WindowManager.h"
#include "widget.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QMenu>
#include <QTime>
#include <QVBoxLayout>

#include <functional>
#include <utility>

TopToolbar::TopToolbar(WindowManager* windows, QWidget* parent) : QWidget(parent), m_wm(windows) {
    // Ventana en la que está la barra (para marcar la pantalla actual en el menú).
    if (qobject_cast<Graph3DWindow*>(parent))
        m_current = 1;
    else if (qobject_cast<FlightView*>(parent))
        m_current = 2;
    setupUI();
    setupConnections();
    setupShortcuts();

    // Estado inicial
    WindowManager* wm = m_wm;
    updateRecordingStatus(wm->isRecording());
    updateReceptionStatus(wm->isReceivingEnabled());
    updateModoArchivo(wm->modoArchivo(), wm->archivoActual());
    updateTimerLabel(wm->tiempoGrabacionTexto());
    if (!wm->modoArchivo())
        labelTiempo->setText(QCoreApplication::translate("TopToolbar", "Tiempo: ") + wm->sessionTimerTexto());
    actualizarEstilosMenu();
}

void TopToolbar::setupUI() {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(6, 4, 6, 4);
    outer->setSpacing(4);
    auto* layout = new QHBoxLayout();
    layout->setSpacing(6);
    outer->addLayout(layout);

    btnRecord = new QPushButton(tr("● Grabar"));
    btnRecord->setProperty("variant", "danger");
    btnRecord->setToolTip(tr("Grabar las muestras en vivo (Ctrl+R)"));
    btnStop = new QPushButton(tr("■ Detener"));
    btnStop->setProperty("variant", "ghost");
    btnStop->setEnabled(false);
    btnVerAntiguos = new QPushButton(tr("Ver antiguos"));
    btnVerAntiguos->setProperty("variant", "ghost");
    btnVerAntiguos->setToolTip(tr("Reproducir una sesión o grabación guardada (Ctrl+O)"));

    // Velocidad y pausa de la reproducción (REN-06). «Máx» es lo más rápido que
    // acepte la interfaz: el archivo entero aparece enseguida, como antes, pero
    // sin congelar la ventana.
    comboVelocidad = new QComboBox();
    comboVelocidad->setToolTip(tr("Velocidad de reproducción"));
    comboVelocidad->setAccessibleName(tr("Velocidad de reproducción"));
    for (const auto& item : {std::pair<const char*, double>{QT_TR_NOOP("Máx"), 0.0}, {"0,5×", 0.5}, {"1×", 1.0},
                             {"2×", 2.0}, {"5×", 5.0}, {"10×", 10.0}})
        comboVelocidad->addItem(tr(item.first), item.second);
    btnPausa = new QPushButton(tr("Pausa"));
    btnPausa->setCheckable(true);
    comboVelocidad->setVisible(false);
    btnPausa->setVisible(false);

    layout->addWidget(btnRecord);
    layout->addWidget(btnStop);
    layout->addWidget(btnVerAntiguos);
    layout->addWidget(comboVelocidad);
    layout->addWidget(btnPausa);
    layout->addStretch();

    labelTiempo = new QLabel(tr("Tiempo: 00:00:00"));
    labelTiempo->setProperty("role", "title");
    layout->addWidget(labelTiempo);
    layout->addStretch();

    btnRxOn = new QPushButton(tr("Recibir datos"));
    btnRxOff = new QPushButton(tr("No recibir"));
    btnRxOn->setCheckable(true);
    btnRxOff->setCheckable(true);
    btnRxOn->setChecked(true);
    btnRxOn->setToolTip(tr("Recepción de datos en vivo (F5 alterna)"));
    btnReset = new QPushButton(tr("Reiniciar"));
    btnReset->setProperty("variant", "ghost");
    btnReset->setToolTip(tr("Cerrar la sesión actual y empezar otra (pide confirmación)"));

    btnMenu = new QPushButton("☰");
    btnMenu->setProperty("variant", "ghost");
    btnMenu->setAccessibleName(tr("Menú"));
    btnMenu->setToolTip(tr("Pantallas, puerto serie y salir"));

    auto* menu = new QMenu(this);
    action2D = menu->addAction(tr("Pantalla Gráficas 2D"));
    action3D = menu->addAction(tr("Pantalla Trayectoria 3D y cámaras"));   // UI-05: no hay OSM
    // UI-07: la pantalla actual va marcada (antes, deshabilitada y pintada de verde).
    action2D->setCheckable(true);
    action3D->setCheckable(true);
    actionFlight = menu->addAction(tr("Pantalla Modo vuelo"));
    actionFlight->setCheckable(true);
    menu->addAction(tr("Pantalla para el público"), this, [this] { m_wm->openPublicView(window()); });
    menu->addAction(tr("Vista en el celular…"), this, [this] { m_wm->openMobileDialog(window()); });
    menu->addSeparator();
    actionConfigCom = menu->addAction(tr("Configurar puerto serie…"));
    // Órdenes a la aviónica (ICD §2.4): con commands.enabled se envían; con solo
    // ui.showCalibration se ven, sin efecto (el firmware tiene que entenderlas).
    actionPing = menu->addAction(tr("Probar el enlace con la aviónica (PING)"));
    actionCalibrarAcc = menu->addAction(tr("Calibrar acelerómetro"));
    actionCalibrarGyro = menu->addAction(tr("Calibrar giroscopio"));
    const bool commands = m_wm->config()->commandsEnabled();
    const bool calibration = commands || m_wm->config()->showCalibration();
    actionPing->setVisible(commands);
    actionCalibrarAcc->setVisible(calibration);
    actionCalibrarGyro->setVisible(calibration);
    menu->addSeparator();
    actionSalir = menu->addAction(tr("Salir del programa"));
    actionSalir->setShortcut(QKeySequence("Ctrl+Q"));
    btnMenu->setMenu(menu);

    layout->addWidget(btnRxOn);
    layout->addWidget(btnRxOff);
    layout->addWidget(btnReset);
    layout->addWidget(btnMenu);

    // UI-02: avisos del centro de notificaciones, con reconocimiento.
    m_banner = new AlertBanner(m_wm->notifications(), this);
    outer->addWidget(m_banner);
}

void TopToolbar::setupConnections() {
    WindowManager* wm = m_wm;

    connect(wm, &WindowManager::recordingStatusChanged, this, &TopToolbar::updateRecordingStatus);
    connect(wm, &WindowManager::recordingTimerUpdated, this, &TopToolbar::updateTimerLabel);
    connect(wm, &WindowManager::sessionTimerUpdated, this, [this](const QString& t){
        if (!m_wm->modoArchivo())
            labelTiempo->setText(tr("Tiempo: ") + t);
    });
    connect(wm, &WindowManager::receptionStatusChanged, this, &TopToolbar::updateReceptionStatus);
    connect(wm, &WindowManager::modoArchivoChanged, this, &TopToolbar::updateModoArchivo);
    connect(wm, &WindowManager::replayProgress, this, [this](qint64 rows, double seconds, int percent) {
        updateReplayProgress(rows, seconds, percent, false);
    });
    connect(wm, &WindowManager::replayFinished, this, [this](qint64 rows) {
        updateReplayProgress(rows, -1, 100, true);
    });
    connect(comboVelocidad, &QComboBox::currentIndexChanged, this, [this](int index) {
        m_wm->setReplaySpeed(comboVelocidad->itemData(index).toDouble());
    });
    connect(btnPausa, &QPushButton::toggled, this, [this](bool paused) {
        btnPausa->setText(paused ? tr("Seguir") : tr("Pausa"));
        m_wm->setReplayPaused(paused);
    });

    connect(btnRecord, &QPushButton::clicked, this, [wm] { wm->iniciarGrabacion(); });
    connect(btnStop, &QPushButton::clicked, this, [wm] { wm->detenerGrabacion(); });
    connect(btnVerAntiguos, &QPushButton::clicked, this, [this] { AppCommands::openReplay(this, m_wm); });
    connect(btnRxOn, &QPushButton::clicked, this, [wm](){ wm->setReceivingEnabled(true); });
    connect(btnRxOff, &QPushButton::clicked, this, [wm](){ wm->setReceivingEnabled(false); });
    connect(btnReset, &QPushButton::clicked, this, [this] { AppCommands::newSession(this, m_wm); });

    // Ventana propia o pestaña de la ventana principal: lo decide WindowManager.
    connect(action2D, &QAction::triggered, this, [this] {
        m_wm->openView(WindowManager::View::Dashboard2D);
        actualizarEstilosMenu();
    });
    connect(action3D, &QAction::triggered, this, [this] {
        m_wm->openView(WindowManager::View::Graphs3D);
        actualizarEstilosMenu();
    });
    connect(actionFlight, &QAction::triggered, this, [this] {
        m_wm->openView(WindowManager::View::Flight);
        actualizarEstilosMenu();
    });
    connect(actionPing, &QAction::triggered, this, [this] { m_wm->sendAvionicsCommand(window(), "PING"); });
    connect(actionCalibrarAcc, &QAction::triggered, this, [this] { m_wm->sendAvionicsCommand(window(), "CAL_ACC"); });
    connect(actionCalibrarGyro, &QAction::triggered, this, [this] { m_wm->sendAvionicsCommand(window(), "CAL_GYRO"); });
    connect(actionConfigCom, &QAction::triggered, this, [this] { m_wm->abrirDialogoSerial(window()); });
    connect(actionSalir, &QAction::triggered, this, [this] { AppCommands::quit(this, m_wm); });
}

// Atajos de la ventana (Documento 8 §6). Dentro de la ventana principal esta
// barra no existe: allí los atajos son del menú principal.
void TopToolbar::setupShortcuts() {
    const auto add = [this](const QString& name, const char* keys, std::function<void()> fn) {
        auto* a = new QAction(name, this);
        a->setShortcut(QKeySequence(QString::fromLatin1(keys)));
        a->setShortcutContext(Qt::WindowShortcut);
        connect(a, &QAction::triggered, this, std::move(fn));
        addAction(a);
        m_shortcuts << a;
    };
    add(tr("Grabar / detener"), "Ctrl+R", [this] { AppCommands::toggleRecording(m_wm); });
    add(tr("Reproducir sesión"), "Ctrl+O", [this] { AppCommands::openReplay(this, m_wm); });
    add(tr("Recibir / no recibir"), "F5", [this] { AppCommands::toggleReception(m_wm); });
    addAction(actionSalir);
    m_shortcuts << actionSalir;
}

void TopToolbar::actualizarEstilosMenu() {
    action2D->setChecked(m_current == 0);
    action3D->setChecked(m_current == 1);
    actionFlight->setChecked(m_current == 2);
}

void TopToolbar::updateRecordingStatus(bool recording) {
    btnRecord->setEnabled(!recording && !m_wm->modoArchivo());
    btnStop->setEnabled(recording);
    if (!recording)
        btnRecord->setText(tr("● Grabar"));
}

void TopToolbar::updateTimerLabel(const QString& tiempo) {
    if (m_wm->isRecording())
        btnRecord->setText(tr("● Grabando ") + tiempo);
}

void TopToolbar::updateReceptionStatus(bool enabled) {
    btnRxOn->setChecked(enabled);
    btnRxOff->setChecked(!enabled);
}

void TopToolbar::updateModoArchivo(bool enabled, const QString& fileName) {
    comboVelocidad->setVisible(enabled);
    btnPausa->setVisible(enabled);
    if (enabled) {
        const int index = comboVelocidad->findData(m_wm->replaySpeed());
        if (index >= 0)
            comboVelocidad->setCurrentIndex(index);
        btnPausa->setChecked(m_wm->isReplayPaused());
        btnRxOn->setEnabled(false);
        btnRxOff->setEnabled(false);
        btnRecord->setEnabled(false);
        btnStop->setEnabled(false);
        labelTiempo->setText(tr("Archivo: ") + fileName);
    } else {
        btnRxOn->setEnabled(true);
        btnRxOff->setEnabled(true);
        btnRecord->setEnabled(!m_wm->isRecording());
        btnStop->setEnabled(m_wm->isRecording());
        labelTiempo->setText(tr("Tiempo: ") + m_wm->sessionTimerTexto());
    }
}

// "Archivo: sesion.csv · 01:23 (45 %)"; al terminar, "(fin)".
void TopToolbar::updateReplayProgress(qint64 rows, double seconds, int percent, bool finished) {
    if (!m_wm->modoArchivo())
        return;
    if (seconds >= 0)
        m_replaySeconds = seconds;
    const QString position = QTime(0, 0).addMSecs(qint64(m_replaySeconds * 1000.0)).toString("HH:mm:ss");
    const QString state = finished ? tr("fin, %1 filas").arg(rows) : QString("%1 %").arg(percent);
    labelTiempo->setText(tr("Archivo: %1 · %2 (%3)").arg(m_wm->archivoActual(), position, state));
}
