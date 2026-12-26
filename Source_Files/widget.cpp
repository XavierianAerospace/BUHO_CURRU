#include "widget.h"
#include "FitScrollArea.h"
#include "FlightMonitor.h"
#include "Graph3DWindow.h"
#include "core/bus/TelemetryBus.h"
#include "core/session/SessionClock.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// Tarjeta del tema: título atenuado y valor (tst_dashboard_snapshot las lee como
// «un QFrame con dos etiquetas»).
QFrame* card(const QString& title, QLabel** value, const QString& role = QStringLiteral("value"))
{
    auto* frame = new QFrame();
    frame->setProperty("role", "card");
    auto* lay = new QVBoxLayout(frame);
    lay->setContentsMargins(8, 4, 8, 4);
    lay->setSpacing(0);
    auto* titleLabel = new QLabel(title, frame);
    titleLabel->setProperty("role", "muted");
    titleLabel->setAlignment(Qt::AlignCenter);
    *value = new QLabel(QStringLiteral("—"), frame);
    (*value)->setProperty("role", role);
    (*value)->setAlignment(Qt::AlignCenter);
    (*value)->setAccessibleName(title);
    lay->addWidget(titleLabel);
    lay->addWidget(*value);
    return frame;
}

} // namespace

Widget::Widget(WindowManager* windows, QWidget* parent)
    : QWidget(parent), m_wm(windows), m_sensorManager(windows->sensorManager())
{
    // La instancia única la controla quien crea la ventana (WindowManager::openView
    // consulta WindowManager::widget()); ya no se fuerza en el constructor (COD-08).
    m_wm->registerWidget(this);

    // DAT-17: límites de presión del sitio (AppConfig: alerts.pressure.*).
    RangeChecker checker;
    const auto aviso = m_wm->config()->pressureWarn();
    const auto critica = m_wm->config()->pressureCrit();
    checker.setPressureLimits(aviso.first, aviso.second, critica.first, critica.second);
    m_model.setRangeChecker(checker);

    setWindowTitle(QCoreApplication::translate("Widget", "XAE_003_Telemetry - Gráficas 2D"));
    setWindowIcon(QIcon(":/assets/logo_xae.png"));
    auto* content = new QWidget();
    auto* grid = new QGridLayout(content);
    grid->setSpacing(4);
    grid->setContentsMargins(4, 4, 4, 4);
    for (int col = 0; col < 4; ++col) grid->setColumnStretch(col, 1);
    for (int row = 0; row < 3; ++row) grid->setRowStretch(row, 1);
    grid->setRowStretch(3, 0);   // fila compacta para el panel de estado inferior

    auto* global = new QVBoxLayout(this);
    global->setContentsMargins(0, 0, 0, 0);
    global->setSpacing(0);
    // Dentro de la ventana principal (ui.shell) sus controles están en la
    // cabecera y en los menús: la barra propia sobraría (y duplicaría los atajos).
    if (!m_wm->shell()) {
        m_topToolbar = new TopToolbar(m_wm, this);
        global->addWidget(m_topToolbar);
    }
    if (m_wm->shell()) {
        global->addWidget(content, 1);
    } else {
        auto* scroll = new FitScrollArea(content, this);
        scroll->setObjectName(QStringLiteral("dashboardScroll"));
        global->addWidget(scroll, 1);
    }

    buildCharts(grid);
    buildServos(grid);
    buildStatusPanel(grid);
    connectSerialIndicators();
    // Suscripción al bus de telemetría (Etapa 2, REN-04): la muestra llega tipada
    // y con precisión completa; ya no se reparsea el texto TCP.
    connect(m_sensorManager->bus(), &TelemetryBus::samplePublished, this, &Widget::onSample, Qt::QueuedConnection);
    connectSession();
    connect(m_wm, &WindowManager::themeChanged, this, &Widget::applyTheme);
}

Widget::~Widget() = default;

void Widget::buildCharts(QGridLayout* grid)
{
    const QVector<ChartSpec>& specs = DashboardViewModel::charts();
    for (int i = 0; i < specs.size(); ++i) {
        auto* panel = new ChartPanel(specs[i], m_wm->themeMode());
        grid->addWidget(panel, specs[i].row, specs[i].column);
        m_panels << panel;
    }
}

// Servos 1 a 4: los que trae la trama (UI-05; antes también 5 y 6, siempre sin dato).
void Widget::buildServos(QGridLayout* grid)
{
    auto* gridServos = new QGridLayout();
    gridServos->setContentsMargins(8, 8, 8, 8);
    gridServos->setSpacing(8);
    for (int i = 0; i < 4; ++i) {
        QFrame* c = card(tr("Servo %1").arg(i + 1), &labelServos[i]);
        c->setMinimumSize(90, 64);
        gridServos->addWidget(c, i / 2, i % 2);
    }
    for (int col = 0; col < 2; ++col) gridServos->setColumnStretch(col, 1);
    for (int row = 0; row < 2; ++row) gridServos->setRowStretch(row, 1);

    auto* servoWidget = new QWidget();
    servoWidget->setLayout(gridServos);
    grid->addWidget(servoWidget, 2, 2, 1, 2);
}

// Panel inferior: ventana de tiempo, indicadores y paquete recibido.
void Widget::buildStatusPanel(QGridLayout* grid)
{
    auto* statusBottomLayout = new QVBoxLayout();
    statusBottomLayout->setContentsMargins(4, 4, 4, 4);
    statusBottomLayout->setSpacing(4);

    auto* indicatorsLayout = new QHBoxLayout();
    indicatorsLayout->setSpacing(8);
    buildTimeWindow(indicatorsLayout);
    buildIndicators(indicatorsLayout);
    statusBottomLayout->addLayout(indicatorsLayout);

    labelRaw = new QLabel(tr("Paquete: ..."));
    labelRaw->setProperty("role", "mono");
    labelRaw->setWordWrap(true);
    labelRaw->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    labelRaw->setAccessibleName(tr("Última trama"));
    labelRaw->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statusBottomLayout->addWidget(labelRaw);

    auto* bottomWidget = new QWidget();
    bottomWidget->setLayout(statusBottomLayout);
    grid->addWidget(bottomWidget, 3, 0, 1, 4);
}

void Widget::buildTimeWindow(QHBoxLayout* row)
{
    auto* winBox = new QFrame();
    winBox->setProperty("role", "card");
    winBox->setMinimumWidth(220);
    auto* winLay = new QVBoxLayout(winBox);
    winLay->setContentsMargins(8, 4, 8, 4);
    winLay->setSpacing(2);

    winText = new QLabel(DashboardViewModel::windowLabel(0));
    winText->setAlignment(Qt::AlignCenter);
    winText->setProperty("role", "heading");

    winSlider = new QSlider(Qt::Horizontal);
    winSlider->setRange(0, 7);
    winSlider->setValue(7);
    winSlider->setTickPosition(QSlider::TicksBelow);
    winSlider->setTickInterval(1);
    winSlider->setAccessibleName(tr("Ventana de tiempo de las gráficas"));
    winLay->addWidget(winText);
    winLay->addWidget(winSlider);
    row->addWidget(winBox);
    connect(winSlider, &QSlider::valueChanged, this, &Widget::onWindowChanged);
}

void Widget::buildIndicators(QHBoxLayout* row)
{
    // UI-05: nombres de lo que muestran. «Paracaídas» se quitó: la trama no lo
    // trae (siempre mostraba «—»).
    row->addWidget(card(tr("Frecuencia"), &m_rateLabel));
    m_rateLabel->setToolTip(tr("Tramas recibidas en el último segundo"));
    row->addWidget(card(tr("Inicio sesión"), &m_startLabel));
    row->addWidget(card(tr("Fecha GPS"), &m_gpsDateLabel));
    row->addWidget(card(tr("Fecha local"), &m_localDateLabel));
    row->addWidget(card(tr("Hora local"), &m_localTimeLabel));
    row->addWidget(card(tr("Puerto"), &labelCom));
    row->addWidget(card(tr("Baudios"), &labelBaud));
}

// Indicadores "Puerto" y "Baudios" (COM-05): estado real del enlace serie.
void Widget::connectSerialIndicators()
{
    connect(m_sensorManager, &SensorManager::serialReconfigured, this,
            [this](const QString& port, int baud, bool ok) {
        if (labelCom->property("fileMode").toBool() || labelBaud->property("fileMode").toBool())
            return;
        labelCom->setText(DashboardViewModel::reconfiguredText(port, ok));
        labelBaud->setText(QString(" %1").arg(baud));
    });
    auto showLink = [this](int state, const QString& detail) {
        if (labelCom->property("fileMode").toBool())
            return;
        labelCom->setText(DashboardViewModel::linkText(state, m_sensorManager->currentPort()));
        labelCom->setToolTip(detail);
    };
    connect(m_sensorManager, &SensorManager::linkStateChanged, this, showLink);
    // Una ventana abierta con la adquisición ya en marcha muestra el estado actual.
    showLink(m_sensorManager->linkState(), QString());
    labelBaud->setText(QString(" %1").arg(m_sensorManager->currentBaud()));
}

void Widget::connectSession()
{
    // REN-02: las muestras se guardan al llegar y la pantalla se actualiza como
    // mucho cada kRefreshMs (40 Hz), sea cual sea la frecuencia de la trama. Si
    // ya pasó ese tiempo desde el último refresco, la muestra que llega se
    // dibuja enseguida; si no, el temporizador refresca al cumplirse (así una
    // muestra no espera a un temporizador recién puesto: menos latencia).
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setTimerType(Qt::PreciseTimer);   // sin el redondeo de ~15,6 ms de Windows
    connect(m_refreshTimer, &QTimer::timeout, this, &Widget::refreshNow);

    // "Frecuencia" (UI-01): tramas recibidas en el último segundo.
    m_rateTimer = new QTimer(this);
    connect(m_rateTimer, &QTimer::timeout, this, [this]() {
        m_rateLabel->setText(DashboardViewModel::rateText(m_tramasEnSegundo, modoArchivo_));
        m_tramasEnSegundo = 0;
    });
    m_rateTimer->start(1000);

    // "Inicio sesión": hora de la primera muestra de la sesión, que lleva el
    // SessionClock de WindowManager (ARQ-02: no depende de esta ventana).
    connect(m_wm->sessionClock(), &SessionClock::started, this, [this](const QDateTime& inicio) {
        m_startLabel->setText(inicio.time().toString("hh:mm:ss"));
    });
    connect(m_wm, &WindowManager::dataResetRequested, this, &Widget::resetCharts);
    connect(m_wm, &WindowManager::modoArchivoChanged, this, &Widget::onFileMode);
}

void Widget::onSample(const SensorData& sample)
{
    // Solo la línea de tiempo actual: en modo archivo, las muestras reproducidas;
    // en vivo, las recibidas (DAT-13, DAT-16).
    if (sample.replayed != m_wm->modoArchivo())
        return;
    m_model.setFlight(m_wm->flight()->alertContext());
    DashboardViewModel::SampleUpdate update = m_model.onSample(sample);
    for (const DashboardViewModel::ChartUpdate& c : update.charts)
        m_panels[c.chart]->addPoint(c, windowSec);
    ++m_tramasEnSegundo;
    m_pendingLabels = std::move(update);
    m_labelsPending = true;
    const qint64 since = m_lastRefresh.isValid() ? m_lastRefresh.elapsed() : kRefreshMs;
    if (since >= kRefreshMs)
        refreshNow();
    else if (!m_refreshTimer->isActive())
        m_refreshTimer->start(int(kRefreshMs - since));
}

void Widget::refreshNow()
{
    m_refreshTimer->stop();
    m_lastRefresh.start();
    for (ChartPanel* panel : std::as_const(m_panels))
        panel->refresh();
    if (!m_labelsPending)
        return;
    m_labelsPending = false;
    const DashboardViewModel::SampleUpdate& update = m_pendingLabels;
    for (int i = 0; i < update.servos.size() && i < 4; ++i)
        labelServos[i]->setText(update.servos[i]);
    // UI-01: solo información medida.
    m_gpsDateLabel->setText(update.gpsDate);
    m_localDateLabel->setText(QDate::currentDate().toString("dd-MM-yy"));
    m_localTimeLabel->setText(QTime::currentTime().toString("hh:mm:ss"));
    labelRaw->setText(update.packet);   // el texto que reciben los clientes TCP
}

void Widget::onWindowChanged(int sliderPosition)
{
    windowSec = DashboardViewModel::windowSecondsAt(sliderPosition);
    winText->setText(DashboardViewModel::windowLabel(windowSec));
    for (ChartPanel* panel : std::as_const(m_panels))
        panel->reframe(windowSec);   // reencuadra sin eliminar datos
}

void Widget::toggleFollow()
{
    const bool follow = !std::all_of(m_panels.cbegin(), m_panels.cend(),
                                     [](const ChartPanel* p) { return p->autoFollow(); });
    for (ChartPanel* panel : std::as_const(m_panels)) {
        panel->setAutoFollow(follow);
        if (follow)
            panel->reframe(windowSec);
    }
}

void Widget::onFileMode(bool enabled, const QString& fileName)
{
    modoArchivo_ = enabled;
    if (enabled) {
        labelCom->setText(tr(" No aplica"));
        labelCom->setProperty("fileMode", true);
        labelBaud->setText(tr(" No aplica"));
        labelBaud->setProperty("fileMode", true);
        setWindowTitle(tr("XAE_003_Telemetry - Gráficas 2D (CSV: %1)").arg(fileName));
    } else {
        labelCom->setProperty("fileMode", false);
        labelCom->setText("...");
        labelBaud->setProperty("fileMode", false);
        labelBaud->setText("...");
        setWindowTitle(tr("XAE_003_Telemetry - Gráficas 2D"));
    }
}

void Widget::applyTheme(Theme::Mode mode)
{
    for (ChartPanel* panel : std::as_const(m_panels))
        panel->applyTheme(mode);
}

void Widget::resetCharts()
{
    m_refreshTimer->stop();
    m_labelsPending = false;
    for (ChartPanel* panel : std::as_const(m_panels))
        panel->clear();
    for (QLabel* l : {m_rateLabel, m_startLabel, m_gpsDateLabel, m_localDateLabel, m_localTimeLabel})
        l->setText(QStringLiteral("—"));
    m_tramasEnSegundo = 0;
    labelRaw->setText(tr("Paquete: ..."));
    for (QLabel* servo : labelServos)
        servo->setText(QStringLiteral("—"));
    m_model.reset();   // la siguiente muestra vuelve a t = 0

    if (m_wm->graph3D())
        m_wm->graph3D()->resetData();
}
