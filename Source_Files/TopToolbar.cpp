#include "TopToolbar.h"
#include "WindowManager.h"
#include "widget.h"
#include "Graph3DWindow.h"
#include "infrastructure/storage/DataPaths.h"
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMenu>
#include <QWidgetAction>
#include <QFileDialog>
#include <QMessageBox>
#include <QCoreApplication>
#include <QTimer>
#include <QTime>

#include <utility>

TopToolbar::TopToolbar(WindowManager* windows, QWidget* parent) : QWidget(parent), m_wm(windows) {
    setupUI();
    setupConnections();

    // Sync initial state
    WindowManager* wm = m_wm;
    updateRecordingStatus(wm->isRecording());
    updateReceptionStatus(wm->isReceivingEnabled());
    updateModoArchivo(wm->modoArchivo(), wm->archivoActual());
    updateTimerLabel(wm->tiempoGrabacionTexto());
    labelTiempo->setText("Tiempo: " + wm->sessionTimerTexto());

    // Detect which window we are in to set menu icons
    if (qobject_cast<Widget*>(parent)) {
        m_pantalla1Activa = true;
    } else if (qobject_cast<Graph3DWindow*>(parent)) {
        m_pantalla1Activa = false;
    }
    actualizarEstilosMenu();
}

void TopToolbar::setupUI() {
    setFixedHeight(40);
    setStyleSheet("background-color: black; color: white;");

    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(5, 0, 5, 0);

    btnRecord = new QPushButton("● Grabar");
    btnRecord->setStyleSheet(
        "QPushButton { color: white; background-color: red; border: none; padding: 6px 14px; font-size: 15px; border-radius: 8px; }"
        "QPushButton:hover { background-color: darkred; }"
    );

    btnStop = new QPushButton("■ Detener");
    btnStop->setStyleSheet(
        "QPushButton { color: white; background-color: transparent; border: none; padding: 6px 14px; font-size: 15px; border-radius: 8px; }"
        "QPushButton:hover { background-color: #444; }"
    );
    btnStop->setEnabled(false);

    btnVerAntiguos = new QPushButton("Ver antiguos");
    btnVerAntiguos->setStyleSheet(
        "QPushButton { color: white; background-color: transparent; border: none; padding: 6px 14px; font-size: 15px; border-radius: 8px; }"
        "QPushButton:hover { background-color: #444; }"
    );

    // Velocidad y pausa de la reproducción (REN-06). «Máx» es lo más rápido que
    // acepte la interfaz: el archivo entero aparece enseguida, como antes, pero
    // sin congelar la ventana.
    comboVelocidad = new QComboBox();
    comboVelocidad->setToolTip("Velocidad de reproducción");
    for (const auto& item : {std::pair<const char*, double>{"Máx", 0.0}, {"0,5×", 0.5}, {"1×", 1.0},
                             {"2×", 2.0}, {"5×", 5.0}, {"10×", 10.0}})
        comboVelocidad->addItem(QString::fromUtf8(item.first), item.second);
    comboVelocidad->setStyleSheet("QComboBox { color: white; background-color: #222; padding: 4px 8px; font-size: 13px; border-radius: 6px; }");
    btnPausa = new QPushButton("Pausa");
    btnPausa->setCheckable(true);
    btnPausa->setStyleSheet(
        "QPushButton { color: white; background-color: transparent; border: none; padding: 6px 10px; font-size: 13px; border-radius: 8px; }"
        "QPushButton:hover { background-color: #444; }"
        "QPushButton:checked { background-color: #ffaa00; color: black; }"
    );
    comboVelocidad->setVisible(false);
    btnPausa->setVisible(false);

    layout->addWidget(btnRecord);
    layout->addWidget(btnStop);
    layout->addWidget(btnVerAntiguos);
    layout->addWidget(comboVelocidad);
    layout->addWidget(btnPausa);
    layout->addStretch();

    labelTiempo = new QLabel("Tiempo: 00:00:00");
    labelTiempo->setStyleSheet("color: white; font-weight: bold; font-size: 18px;");
    layout->addWidget(labelTiempo);
    layout->addStretch();

    btnRxOn = new QPushButton("Recibir datos");
    btnRxOff = new QPushButton("No recibir");
    btnRxOn->setCheckable(true);
    btnRxOff->setCheckable(true);

    QString rxStyle = R"(
        QPushButton { color: white; background-color: black; padding: 6px 10px; font-size: 13px; border-radius: 8px; }
        QPushButton:hover { background-color: #444; }
        QPushButton:checked#btnRxOn { color: black; background-color: #00cc44; }
        QPushButton:checked#btnRxOff { background-color: #b33939; }
    )";
    btnRxOn->setObjectName("btnRxOn");
    btnRxOff->setObjectName("btnRxOff");
    btnRxOn->setStyleSheet(rxStyle);
    btnRxOff->setStyleSheet(rxStyle);
    btnRxOn->setChecked(true);

    btnReset = new QPushButton("Reiniciar");
    btnReset->setStyleSheet(
        "QPushButton { color: white; background-color: black; padding: 6px 10px; font-size: 13px; border-radius: 8px; }"
        "QPushButton:hover { background-color: #444; }"
        "QPushButton:pressed { background-color: #ffaa00; }"
    );

    btnMenu = new QPushButton();
    btnMenu->setIcon(QIcon(":/assets/Menu.png"));
    btnMenu->setIconSize(QSize(35, 35));
    btnMenu->setStyleSheet("background-color: transparent; border: none;");

    QMenu* menu = new QMenu(this);
    menu->setStyleSheet(R"(
        QMenu {
            background-color: black;
            color: white;
        }
        QMenu::item {
            padding: 6px 24px;
            background-color: black;
            color: white;
        }
        QMenu::item:disabled {
            background-color: green;
            color: white;
        }
        QMenu::item:selected:enabled {
            background-color: #444;
        }
    )");

    action2D = menu->addAction("Pantalla Gráficas 2D");
    action3D = menu->addAction("Pantalla Gráficas 3D y OSM");
    menu->addSeparator();
    actionConfigCom = menu->addAction("Configurar COM y Baud");
    actionCalibrarAcc = menu->addAction("Calibrar Acelerómetro");
    actionCalibrarGyro = menu->addAction("Calibrar Giroscopio");
    menu->addSeparator();

    QWidgetAction* cerrarWidgetAction = new QWidgetAction(this);
    QPushButton* cerrarBtn = new QPushButton("Close the program");
    cerrarBtn->setStyleSheet("color: white; background-color: red; border: none; padding: 4px;");
    cerrarWidgetAction->setDefaultWidget(cerrarBtn);
    menu->addAction(cerrarWidgetAction);

    btnMenu->setMenu(menu);

    layout->addWidget(btnRxOn);
    layout->addWidget(btnRxOff);
    layout->addWidget(btnReset);
    layout->addWidget(btnMenu);

    connect(cerrarBtn, &QPushButton::clicked, this, &TopToolbar::onActionCerrarTriggered);
}

void TopToolbar::setupConnections() {
    WindowManager* wm = m_wm;

    connect(wm, &WindowManager::recordingStatusChanged, this, &TopToolbar::updateRecordingStatus);
    connect(wm, &WindowManager::recordingTimerUpdated, this, &TopToolbar::updateTimerLabel);
    connect(wm, &WindowManager::sessionTimerUpdated, this, [this](const QString& t){
        if (!m_wm->modoArchivo()) {
            labelTiempo->setText("Tiempo: " + t);
        }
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
        btnPausa->setText(paused ? "Seguir" : "Pausa");
        m_wm->setReplayPaused(paused);
    });

    connect(btnRecord, &QPushButton::clicked, this, &TopToolbar::onBtnRecordClicked);
    connect(btnStop, &QPushButton::clicked, this, &TopToolbar::onBtnStopClicked);
    connect(btnVerAntiguos, &QPushButton::clicked, this, &TopToolbar::onBtnVerAntiguosClicked);
    connect(btnRxOn, &QPushButton::clicked, this, [wm](){ wm->setReceivingEnabled(true); });
    connect(btnRxOff, &QPushButton::clicked, this, [wm](){ wm->setReceivingEnabled(false); });
    connect(btnReset, &QPushButton::clicked, this, &TopToolbar::onBtnResetClicked);

    connect(action2D, &QAction::triggered, this, &TopToolbar::onAction2DTriggered);
    connect(action3D, &QAction::triggered, this, &TopToolbar::onAction3DTriggered);
    connect(actionConfigCom, &QAction::triggered, this, &TopToolbar::onActionConfigComTriggered);
}

void TopToolbar::actualizarEstilosMenu() {
    action2D->setEnabled(!m_pantalla1Activa);
    action3D->setEnabled(m_pantalla1Activa);
}

void TopToolbar::updateRecordingStatus(bool recording) {
    if (recording) {
        btnRecord->setStyleSheet(
            "QPushButton { color: red; background-color: black; border: none; padding: 6px 14px; font-size: 15px; border-radius: 8px; }"
            "QPushButton:hover { background-color: #222; }"
        );
        btnRecord->setEnabled(false);
        btnStop->setEnabled(true);
    } else {
        btnRecord->setText("● Grabar");
        btnRecord->setStyleSheet(
            "QPushButton { color: white; background-color: red; border: none; padding: 6px 14px; font-size: 15px; border-radius: 8px; }"
            "QPushButton:hover { background-color: darkred; }"
        );
        btnRecord->setEnabled(true);
        btnStop->setEnabled(false);
    }
}

void TopToolbar::updateTimerLabel(const QString& tiempo) {
    if (m_wm->isRecording()) {
        btnRecord->setText("● Grabando " + tiempo);
    }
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
        labelTiempo->setText("Archivo: " + fileName);
    } else {
        btnRxOn->setEnabled(true);
        btnRxOff->setEnabled(true);
        btnRecord->setEnabled(true);
        btnStop->setEnabled(false);
        labelTiempo->setText("Tiempo: " + m_wm->sessionTimerTexto());
    }
}

// "Archivo: sesion.csv · 01:23 (45 %)"; al terminar, "(fin)".
void TopToolbar::updateReplayProgress(qint64 rows, double seconds, int percent, bool finished) {
    if (!m_wm->modoArchivo())
        return;
    if (seconds >= 0)
        m_replaySeconds = seconds;
    const QString position = QTime(0, 0).addMSecs(qint64(m_replaySeconds * 1000.0)).toString("HH:mm:ss");
    const QString state = finished ? QString("fin, %1 filas").arg(rows) : QString("%1 %").arg(percent);
    labelTiempo->setText(QString("Archivo: %1 · %2 (%3)").arg(m_wm->archivoActual(), position, state));
}

void TopToolbar::onBtnRecordClicked() {
    m_wm->iniciarGrabacion();
}

void TopToolbar::onBtnStopClicked() {
    m_wm->detenerGrabacion();
}

void TopToolbar::onBtnVerAntiguosClicked() {
    SensorManager* manager = m_wm->sensorManager();
    if (!manager) return;

    // Las sesiones están en la carpeta de datos (ARQ-04), no en "../data".
    const QString carpeta = DataPaths::sessionsDir();
    QDir().mkpath(carpeta);
    QString file = QFileDialog::getOpenFileName(this, "Abrir sesión CSV", carpeta,
                                                "Sesiones y grabaciones (*.csv)");
    if (file.isEmpty()) return;

    // Primero se carga; solo si funciona se entra en modo archivo. Antes un
    // archivo ilegible dejaba la recepción desactivada sin aviso (UI-04).
    if (!manager->loadFromCsv(file)) {
        QMessageBox::warning(this, "Ver antiguos",
                             QString("No se pudo reproducir %1:\n%2").arg(QFileInfo(file).fileName(), manager->lastError()));
        return;
    }
    m_wm->setModoArchivo(true, QFileInfo(file).fileName());
}

void TopToolbar::onBtnResetClicked() {
    // Confirmación (UI-10): "Reiniciar" borra las gráficas y cierra la sesión actual.
    const auto respuesta = QMessageBox::question(
        this, "Reiniciar",
        "Se borrarán las gráficas y se cerrará la sesión actual (sus archivos quedan guardados).\n"
        "¿Desea continuar?",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (respuesta != QMessageBox::Yes) return;

    m_wm->requestReset();
    m_wm->setModoArchivo(false);
}

// Ventana propia o pestaña de la ventana principal (ui.shell): lo decide
// WindowManager.
void TopToolbar::onAction2DTriggered() {
    m_wm->openView(WindowManager::View::Dashboard2D);
}

void TopToolbar::onAction3DTriggered() {
    m_wm->openView(WindowManager::View::Graphs3D);
}

void TopToolbar::onActionConfigComTriggered() {
    m_wm->abrirDialogoSerial();
}

void TopToolbar::onActionCerrarTriggered() {
    QMessageBox msgBox;
    msgBox.setIcon(QMessageBox::Critical);
    msgBox.setWindowTitle("Exit Confirmation");
    msgBox.setText("Are you sure about closing the program?");
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msgBox.setDefaultButton(QMessageBox::No);
    msgBox.setWindowIcon(QIcon(":/assets/logo_xae.png"));
    if (msgBox.exec() == QMessageBox::Yes) {
        QCoreApplication::quit();
    }
}
