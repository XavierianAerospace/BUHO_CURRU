#include "MainShell.h"

#include "AlertBanner.h"
#include "AppCommands.h"
#include "AttitudeView.h"
#include "DiagnosticsView.h"
#include "FitScrollArea.h"
#include "FlightView.h"
#include "Graph3DWindow.h"
#include "NotificationCenter.h"
#include "SessionsView.h"
#include "SettingsView.h"
#include "ViewersPanel.h"
#include "widget.h"
#include "core/bus/TelemetryBus.h"
#include "infrastructure/process/ProcessSupervisor.h"

#include <QCoreApplication>
#include <QAction>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

struct ModuleInfo {
    MainShell::Module module;
    const char* glyph;
    const char* title;
    const char* tip;
};

// Orden de la navegación y de los atajos Ctrl+1…8.
const ModuleInfo kModules[] = {
    {MainShell::Module::Operation, "◉", QT_TRANSLATE_NOOP("MainShell", "Operación"), QT_TRANSLATE_NOOP("MainShell", "Gráficas 2D, servos e indicadores")},
    {MainShell::Module::Trajectory, "⤴", QT_TRANSLATE_NOOP("MainShell", "Trayectoria"), QT_TRANSLATE_NOOP("MainShell", "Trayectoria 3D y cámaras")},
    {MainShell::Module::Attitude, "✈", QT_TRANSLATE_NOOP("MainShell", "Actitud"), QT_TRANSLATE_NOOP("MainShell", "Horizonte artificial, roll, pitch y rumbo")},
    {MainShell::Module::Viewers, "🗺", QT_TRANSLATE_NOOP("MainShell", "Visores"), QT_TRANSLATE_NOOP("MainShell", "Visor de actitud y mapa offline (procesos externos)")},
    {MainShell::Module::Sessions, "⏺", QT_TRANSLATE_NOOP("MainShell", "Sesiones"), QT_TRANSLATE_NOOP("MainShell", "Sesiones guardadas: reproducir, exportar, nueva sesión")},
    {MainShell::Module::Settings, "⚙", QT_TRANSLATE_NOOP("MainShell", "Configuración"), QT_TRANSLATE_NOOP("MainShell", "Puerto serie, operador, tema y otras claves")},
    {MainShell::Module::Diagnostics, "🩺", QT_TRANSLATE_NOOP("MainShell", "Diagnóstico"), QT_TRANSLATE_NOOP("MainShell", "Contadores, procesos, avisos y última trama")},
    {MainShell::Module::Flight, "🚀", QT_TRANSLATE_NOOP("MainShell", "Modo vuelo"), QT_TRANSLATE_NOOP("MainShell", "Lanzamiento y recuperación: fase, lista previa, posición y caída")},
};

QString linkName(int state)
{
    switch (state) {
    case SensorManager::Open:         return QCoreApplication::translate("MainShell", "abierto");
    case SensorManager::Opening:      return QCoreApplication::translate("MainShell", "abriendo");
    case SensorManager::Reconnecting: return QCoreApplication::translate("MainShell", "reconectando");
    default:                          return QCoreApplication::translate("MainShell", "cerrado");
    }
}

Theme::Level linkLevel(int state)
{
    switch (state) {
    case SensorManager::Open: return Theme::Level::Ok;
    case SensorManager::Opening: return Theme::Level::Off;
    case SensorManager::Reconnecting: return Theme::Level::Warn;
    default: return Theme::Level::Crit;
    }
}

QString processName(int state)
{
    switch (state) {
    case ProcessSupervisor::Starting:   return QCoreApplication::translate("MainShell", "arrancando");
    case ProcessSupervisor::Running:    return QCoreApplication::translate("MainShell", "en marcha");
    case ProcessSupervisor::Restarting: return QCoreApplication::translate("MainShell", "reiniciando");
    case ProcessSupervisor::Stopping:   return QCoreApplication::translate("MainShell", "deteniéndose");
    case ProcessSupervisor::Failed:     return QCoreApplication::translate("MainShell", "falló");
    default:                            return QCoreApplication::translate("MainShell", "detenido");
    }
}

QToolButton* segment(QWidget* parent, const QString& accessible)
{
    auto* b = new QToolButton(parent);
    b->setProperty("variant", "ghost");
    b->setAutoRaise(true);
    b->setAccessibleName(accessible);
    b->setToolButtonStyle(Qt::ToolButtonTextOnly);
    return b;
}

void setLevel(QWidget* w, Theme::Level level)
{
    static const char* names[] = {"off", "ok", "warn", "crit"};
    w->setProperty("level", names[int(level)]);
}

} // namespace

MainShell::MainShell(WindowManager* windows, ProcessSupervisor* processes, QWidget* parent)
    : QMainWindow(parent), m_wm(windows), m_processes(processes)
{
    setWindowTitle("XAE_003_Telemetry");
    setWindowIcon(QIcon(":/assets/logo_xae.png"));
    // Antes de crear las vistas: así no montan su barra superior propia.
    m_wm->setShell(this);

    auto* central = new QWidget(this);
    auto* outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->addWidget(buildHeader());
    m_banner = new AlertBanner(m_wm->notifications(), central);
    outer->addWidget(m_banner);
    auto* body = new QHBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    body->addWidget(buildNavRail());
    m_stack = new QStackedWidget(central);
    body->addWidget(m_stack, 1);
    outer->addLayout(body, 1);
    setCentralWidget(central);

    buildMenus();
    buildStatusBar();

    connect(m_wm, &WindowManager::sessionTimerUpdated, this, [this](const QString&) { refreshHeader(); });
    connect(m_wm, &WindowManager::recordingStatusChanged, this, [this](bool) { refreshHeader(); refreshStatus(); });
    connect(m_wm, &WindowManager::recordingTimerUpdated, this, [this](const QString&) { refreshHeader(); refreshStatus(); });
    connect(m_wm, &WindowManager::receptionStatusChanged, this, [this](bool) { refreshStatus(); });
    connect(m_wm, &WindowManager::modoArchivoChanged, this, [this](bool, const QString&) { refreshHeader(); refreshStatus(); });
    connect(m_wm, &WindowManager::replayProgress, this, [this](qint64, double, int) { refreshHeader(); });
    connect(m_wm, &WindowManager::themeChanged, this, [this](Theme::Mode) { refreshHeader(); });
    connect(m_wm->notifications(), &NotificationCenter::changed, this, &MainShell::refreshHeader);
    if (SensorManager* manager = m_wm->sensorManager()) {
        connect(manager, &SensorManager::linkStateChanged, this, [this](int, const QString&) { refreshStatus(); });
        connect(manager, &SensorManager::serialReconfigured, this, [this](const QString&, int, bool) { refreshStatus(); });
        connect(manager->bus(), &TelemetryBus::samplePublished, this, [this](const SensorData&) {
            ++m_framesThisSecond;
            m_lastSampleMs = QDateTime::currentMSecsSinceEpoch();
        });
    }
    if (m_processes) {
        connect(m_processes, &ProcessSupervisor::stateChanged, this, [this](const QString& name, int state, const QString&) {
            m_processStates.insert(name, state);
            refreshStatus();
        });
    }
    auto* tick = new QTimer(this);
    connect(tick, &QTimer::timeout, this, [this] {
        m_rateHz = m_framesThisSecond;
        m_framesThisSecond = 0;
        refreshStatus();
    });
    tick->start(1000);

    refreshHeader();
    refreshStatus();
    showModule(Module::Operation);
}

// ---- cabecera ---------------------------------------------------------------

QWidget* MainShell::buildHeader()
{
    auto* header = new QFrame(this);
    header->setProperty("role", "card");
    auto* lay = new QHBoxLayout(header);
    lay->setContentsMargins(12, 6, 12, 6);
    lay->setSpacing(12);
    auto* title = new QLabel("XAE_003_Telemetry", header);
    title->setProperty("role", "title");
    m_recButton = new QToolButton(header);
    m_recButton->setAccessibleName(tr("Grabación"));
    m_recButton->setToolTip(tr("Grabar o detener la grabación (Ctrl+R)"));
    connect(m_recButton, &QToolButton::clicked, this, [this] { AppCommands::toggleRecording(m_wm); });
    m_sessionLabel = new QLabel(header);
    m_sessionLabel->setProperty("role", "heading");
    m_sessionLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_sessionLabel->setAccessibleName(tr("Tiempo de sesión"));
    m_alertsButton = new QToolButton(header);
    m_alertsButton->setProperty("variant", "ghost");
    m_alertsButton->setAccessibleName(tr("Avisos"));
    m_alertsButton->setToolTip(tr("Avisos sin reconocer: abre Diagnóstico"));
    connect(m_alertsButton, &QToolButton::clicked, this, [this] { showModule(Module::Diagnostics); });
    m_themeButton = new QToolButton(header);
    m_themeButton->setProperty("variant", "ghost");
    m_themeButton->setAccessibleName(tr("Tema claro u oscuro"));
    m_themeButton->setToolTip(tr("Cambiar entre el tema oscuro y el claro (se guarda)"));
    connect(m_themeButton, &QToolButton::clicked, this, [this] {
        m_wm->setThemeMode(m_wm->themeMode() == Theme::Mode::Dark ? Theme::Mode::Light : Theme::Mode::Dark, true);
    });
    lay->addWidget(title);
    lay->addWidget(m_recButton);
    lay->addWidget(m_sessionLabel, 1);
    lay->addWidget(m_alertsButton);
    lay->addWidget(m_themeButton);
    return header;
}

void MainShell::refreshHeader()
{
    const bool rec = m_wm->isRecording();
    m_recButton->setText(rec ? tr("■ REC %1").arg(m_wm->tiempoGrabacionTexto()) : tr("● Grabar"));
    m_recButton->setProperty("variant", rec ? "danger" : "");
    m_recButton->setEnabled(!m_wm->modoArchivo());
    m_recButton->style()->unpolish(m_recButton);
    m_recButton->style()->polish(m_recButton);
    m_sessionLabel->setText(m_wm->modoArchivo() ? tr("Archivo: %1").arg(m_wm->archivoActual())
                                                : tr("Sesión %1").arg(m_wm->sessionTimerTexto()));
    m_sessionLabel->setToolTip(m_sessionLabel->text());
    int pending = 0;
    for (const Notification& n : m_wm->notifications()->all())
        pending += (!n.acknowledged && (n.level == Theme::Level::Warn || n.level == Theme::Level::Crit)) ? 1 : 0;
    m_alertsButton->setText(pending > 0 ? tr("▲ %1 avisos").arg(pending) : tr("Sin avisos"));
    m_themeButton->setText(m_wm->themeMode() == Theme::Mode::Dark ? tr("☀ Claro") : tr("☾ Oscuro"));
    if (m_lightThemeAction)
        m_lightThemeAction->setChecked(m_wm->themeMode() == Theme::Mode::Light);
    if (m_recordAction)
        m_recordAction->setChecked(rec);
}

QString MainShell::headerText() const
{
    return QStringList{m_recButton->text(), m_sessionLabel->text(), m_alertsButton->text(), m_themeButton->text()}
        .join(" | ");
}

// ---- navegación ---------------------------------------------------------------

QWidget* MainShell::buildNavRail()
{
    auto* rail = new QFrame(this);
    rail->setProperty("role", "card");
    auto* lay = new QVBoxLayout(rail);
    lay->setContentsMargins(0, 8, 0, 8);
    lay->setSpacing(2);
    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);
    int index = 0;
    for (const ModuleInfo& info : kModules) {
        auto* b = new QToolButton(rail);
        b->setProperty("role", "nav");
        b->setCheckable(true);
        b->setText(QStringLiteral("%1  %2").arg(QString::fromUtf8(info.glyph), tr(info.title)));
        b->setToolTip(tr("%1 (Ctrl+%2)").arg(tr(info.tip)).arg(index + 1));
        b->setAccessibleName(tr(info.title));
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_navGroup->addButton(b, index);
        m_navButtons << b;
        lay->addWidget(b);
        ++index;
    }
    lay->addStretch();
    connect(m_navGroup, &QButtonGroup::idClicked, this, [this](int id) { showModule(Module(id)); });
    return rail;
}

QToolButton* MainShell::navButton(Module module) const
{
    return m_navButtons.value(int(module));
}

QWidget* MainShell::ensurePage(Module module)
{
    if (const auto* container = m_pages.value(int(module)))
        return container->content();
    QWidget* page = nullptr;
    switch (module) {
    case Module::Operation:
        page = m_wm->widget() ? static_cast<QWidget*>(m_wm->widget())
                              : (m_wm->sensorManager() ? new Widget(m_wm) : nullptr);
        break;
    case Module::Trajectory:
        page = m_wm->graph3D() ? static_cast<QWidget*>(m_wm->graph3D())
                               : (m_wm->sensorManager() ? new Graph3DWindow(m_wm) : nullptr);
        break;
    case Module::Attitude:
        page = new AttitudeView(m_wm);
        break;
    case Module::Viewers:
        page = new ViewersPanel(m_processes, [this](const QString& name) {
            return m_viewerStarter ? m_viewerStarter(name) : tr("Lanzador no disponible");
        });
        break;
    case Module::Sessions:
        page = new SessionsView(m_wm);
        break;
    case Module::Flight: {
        auto* flight = m_wm->flightView() ? m_wm->flightView() : new FlightView(m_wm);
        m_wm->registerFlightView(flight);
        page = flight;
        break;
    }
    case Module::Settings:
        page = new SettingsView(m_wm);
        break;
    case Module::Diagnostics:
        page = new DiagnosticsView(m_wm, m_processes, [this] { return m_clientCounter ? m_clientCounter() : -1; });
        break;
    }
    if (!page) {
        // Sin adquisición no hay vistas de datos: se explica en lugar de dejar un hueco.
        auto* empty = new QLabel(tr("Esta vista necesita la adquisición en marcha (pulse «Iniciar adquisición»)."));
        empty->setAlignment(Qt::AlignCenter);
        empty->setProperty("role", "muted");
        page = empty;
    }
    page->setWindowFlags(Qt::Widget);
    auto* scroll = new FitScrollArea(page, m_stack);
    m_stack->addWidget(scroll);
    m_pages.insert(int(module), scroll);
    return page;
}

void MainShell::showModule(Module module)
{
    ensurePage(module);
    m_stack->setCurrentWidget(m_pages.value(int(module)));
    if (QToolButton* b = navButton(module))
        b->setChecked(true);
    setWindowTitle(tr("XAE_003_Telemetry · %1").arg(tr(kModules[int(module)].title)));
}

MainShell::Module MainShell::currentModule() const
{
    const QWidget* current = m_stack->currentWidget();
    for (auto it = m_pages.cbegin(); it != m_pages.cend(); ++it)
        if (it.value() == current)
            return Module(it.key());
    return Module::Operation;
}

QWidget* MainShell::modulePage(Module module) const
{
    const auto* container = m_pages.value(int(module));
    return container ? container->content() : nullptr;
}

void MainShell::showView(WindowManager::View view)
{
    showModule(view == WindowManager::View::Dashboard2D ? Module::Operation
               : view == WindowManager::View::Graphs3D  ? Module::Trajectory : Module::Flight);
}

int MainShell::viewCount() const
{
    int n = 0;
    for (Module m : {Module::Operation, Module::Trajectory}) {
        QWidget* page = modulePage(m);
        n += (qobject_cast<Widget*>(page) || qobject_cast<Graph3DWindow*>(page)) ? 1 : 0;
    }
    return n;
}

// ---- menús y atajos (Documento 8 §6) ------------------------------------------

QAction* MainShell::addMenuAction(QMenu* menu, const QString& text, const QString& keys, std::function<void()> fn)
{
    QAction* a = menu->addAction(text);
    if (!keys.isEmpty())
        a->setShortcut(QKeySequence(keys));
    connect(a, &QAction::triggered, this, std::move(fn));
    m_actions << a;
    return a;
}

void MainShell::buildMenus()
{
    QMenu* file = menuBar()->addMenu(tr("&Archivo"));
    addMenuAction(file, tr("Reproducir sesión…"), "Ctrl+O", [this] { AppCommands::openReplay(this, m_wm); });
    addMenuAction(file, tr("Sesiones guardadas"), "", [this] { showModule(Module::Sessions); });
    file->addSeparator();
    addMenuAction(file, tr("Salir"), "Ctrl+Q", [this] { AppCommands::quit(this, m_wm); });

    QMenu* acq = menuBar()->addMenu(tr("A&dquisición"));
    m_receiveAction = addMenuAction(acq, tr("Recibir datos"), "F5", [this] { AppCommands::toggleReception(m_wm); });
    m_receiveAction->setCheckable(true);
    m_recordAction = addMenuAction(acq, tr("Grabar"), "Ctrl+R", [this] { AppCommands::toggleRecording(m_wm); });
    m_recordAction->setCheckable(true);
    addMenuAction(acq, tr("Nueva sesión…"), "", [this] { AppCommands::newSession(this, m_wm); });
    acq->addSeparator();
    addMenuAction(acq, tr("Configurar puerto serie…"), "", [this] { m_wm->abrirDialogoSerial(this); });
    const bool commands = m_wm->config()->commandsEnabled();
    if (commands)
        addMenuAction(acq, tr("Probar el enlace con la aviónica (PING)"), "", [this] { m_wm->sendAvionicsCommand(this, "PING"); });
    if (commands || m_wm->config()->showCalibration()) {
        QAction* acc = addMenuAction(acq, tr("Calibrar acelerómetro"), "", [this] { m_wm->sendAvionicsCommand(this, "CAL_ACC"); });
        QAction* gyro = addMenuAction(acq, tr("Calibrar giroscopio"), "", [this] { m_wm->sendAvionicsCommand(this, "CAL_GYRO"); });
        if (!commands) {
            acc->setToolTip(tr("Sin efecto: las órdenes a la aviónica están desactivadas (commands.enabled)"));
            gyro->setToolTip(acc->toolTip());
        }
    }

    QMenu* view = menuBar()->addMenu(tr("&Ver"));
    int index = 1;
    for (const ModuleInfo& info : kModules) {
        const Module m = info.module;
        addMenuAction(view, tr(info.title), QStringLiteral("Ctrl+%1").arg(index++),
                      [this, m] { showModule(m); });
    }
    view->addSeparator();
    addMenuAction(view, tr("Pantalla para el público"), "", [this] { m_wm->openPublicView(this); });
    addMenuAction(view, tr("Vista en el celular…"), "", [this] { m_wm->openMobileDialog(this); });
    addMenuAction(view, tr("Pausar o seguir las gráficas"), "", [this] {
        if (auto* w = qobject_cast<Widget*>(ensurePage(Module::Operation)))
            w->toggleFollow();
    });
    addMenuAction(view, tr("Pantalla completa"), "F11", [this] { isFullScreen() ? showNormal() : showFullScreen(); });
    m_lightThemeAction = addMenuAction(view, tr("Tema claro"), "", [this] {
        m_wm->setThemeMode(m_lightThemeAction->isChecked() ? Theme::Mode::Light : Theme::Mode::Dark, true);
    });
    m_lightThemeAction->setCheckable(true);

    QMenu* help = menuBar()->addMenu(tr("Ay&uda"));
    addMenuAction(help, tr("Atajos de teclado"), "F1", [this] {
        QMessageBox::information(this, tr("Atajos de teclado"),
            tr("Ctrl+1…8  módulos\nCtrl+R  grabar / detener\nCtrl+O  reproducir una sesión\n"
            "F5  recibir / no recibir datos\nEspacio (en una gráfica)  pausar / seguir\n"
            "F11  pantalla completa\nCtrl+Q  salir"));
    });
    addMenuAction(help, tr("Acerca de XAE_003_Telemetry"), "", [this] {
        QMessageBox::about(this, "XAE_003_Telemetry",
                           tr("XAE_003_Telemetry %1\n\nEstación de tierra de telemetría.\n"
                                   "Aplicación 003 del Semillero XavierianAerospace (XAE).\n\n"
                                   "Licencia GPL-3.0-or-later.").arg(QCoreApplication::applicationVersion()));
    });
}

QList<QAction*> MainShell::menuActions() const
{
    return m_actions;
}

// ---- barra de estado ------------------------------------------------------------

void MainShell::buildStatusBar()
{
    m_serialSegment = segment(this, tr("Puerto serie"));
    m_rxSegment = segment(this, tr("Recepción"));
    m_recSegment = segment(this, tr("Estado de la grabación"));
    m_viewersSegment = segment(this, tr("Visores externos"));
    m_tcpSegment = segment(this, tr("Telemetría TCP"));
    m_rxSegment->setToolTip(tr("Pulsar para recibir o dejar de recibir datos (F5)"));
    for (QToolButton* s : {m_serialSegment, m_rxSegment, m_recSegment, m_viewersSegment, m_tcpSegment}) {
        statusBar()->addWidget(s);
        if (s != m_rxSegment) {
            s->setToolTip(tr("Abre Diagnóstico"));
            connect(s, &QToolButton::clicked, this, [this] { showModule(Module::Diagnostics); });
        }
    }
    connect(m_rxSegment, &QToolButton::clicked, this, [this] { AppCommands::toggleReception(m_wm); });
}

void MainShell::refreshStatus()
{
    SensorManager* manager = m_wm->sensorManager();
    if (manager) {
        const int link = manager->linkState();
        QString text = tr("%1 Serie %2 %3 · %4").arg(Theme::levelGlyph(linkLevel(link)), manager->currentPort())
                           .arg(manager->currentBaud()).arg(linkName(link));
        if (m_wm->modoArchivo())
            text += tr(" · reproduciendo");
        else
            text += QStringLiteral(" · %1 Hz").arg(m_rateHz);
        if (m_lastSampleMs >= 0)
            text += tr(" · última %1 s").arg(double(QDateTime::currentMSecsSinceEpoch() - m_lastSampleMs) / 1000.0, 0, 'f', 1);
        m_serialSegment->setText(text);
        setLevel(m_serialSegment, linkLevel(link));
    } else {
        m_serialSegment->setText(tr("○ Serie sin iniciar"));
        setLevel(m_serialSegment, Theme::Level::Off);
    }
    const bool rx = m_wm->isReceivingEnabled();
    m_rxSegment->setText(m_wm->modoArchivo() ? tr("○ Rx (modo archivo)")
                                             : (rx ? tr("✔ Rx activa") : tr("▲ Rx en pausa")));
    setLevel(m_rxSegment, rx ? Theme::Level::Ok : Theme::Level::Warn);
    if (m_receiveAction)
        m_receiveAction->setChecked(rx);
    const bool rec = m_wm->isRecording();
    m_recSegment->setText(rec ? tr("● REC %1").arg(m_wm->tiempoGrabacionTexto()) : tr("○ REC no"));
    setLevel(m_recSegment, rec ? Theme::Level::Crit : Theme::Level::Off);
    QStringList viewers;
    for (auto it = m_processStates.cbegin(); it != m_processStates.cend(); ++it)
        viewers << it.key() + ": " + processName(it.value());
    viewers.sort();
    m_viewersSegment->setText(viewers.isEmpty() ? tr("○ Visores: ninguno")
                                                : tr("Visores: ") + viewers.join(", "));
    const int clients = m_clientCounter ? m_clientCounter() : -1;
    m_tcpSegment->setText(clients < 0 ? tr("TCP —") : tr("TCP %1 clientes").arg(clients));
    for (QToolButton* s : {m_serialSegment, m_rxSegment, m_recSegment}) {
        s->style()->unpolish(s);
        s->style()->polish(s);
    }
}

QString MainShell::statusText() const
{
    return QStringList{m_serialSegment->text(), m_rxSegment->text(), m_recSegment->text(), m_viewersSegment->text(),
                       m_tcpSegment->text()}.join(" | ");
}

void MainShell::setViewerStarter(ViewerStarter starter)
{
    m_viewerStarter = std::move(starter);
}

void MainShell::setTopicClientCounter(std::function<int()> counter)
{
    m_clientCounter = std::move(counter);
    refreshStatus();
}

// Cerrar la ventana es salir: con una grabación en curso, se pide confirmación.
void MainShell::closeEvent(QCloseEvent* event)
{
    if (m_wm->isRecording()
        && !m_wm->confirm(this, tr("Salir"), tr("Hay una grabación en curso. Si sale, se cerrará completa.\n¿Desea salir?"))) {
        event->ignore();
        return;
    }
    event->accept();
}
