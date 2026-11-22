#include "widget.h"
#include "Graph3DWindow.h"
#include "core/bus/TelemetryBus.h"
#include "core/session/SessionClock.h"

#include <QDateTime>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QVBoxLayout>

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

    setWindowTitle("FRECCIA_XAE - Gráficas 2D");
    setStyleSheet("background-color: black;");
    auto* grid = new QGridLayout();
    grid->setSpacing(0);
    grid->setContentsMargins(0, 0, 0, 0);
    for (int col = 0; col < 4; ++col) grid->setColumnStretch(col, 1);
    for (int row = 0; row < 3; ++row) grid->setRowStretch(row, 1);
    grid->setRowStretch(3, 0);   // fila compacta para el panel de estado inferior
    setWindowIcon(QIcon(":/assets/logo_xae.png"));

    m_topToolbar = new TopToolbar(m_wm, this);
    auto* global = new QVBoxLayout(this);
    global->setContentsMargins(0, 0, 0, 0);
    global->setSpacing(0);
    global->addWidget(m_topToolbar);
    global->addLayout(grid);

    buildCharts(grid);
    buildServos(grid);
    buildStatusPanel(grid);
    connectSerialIndicators();
    // Suscripción al bus de telemetría (Etapa 2, REN-04): la muestra llega tipada
    // y con precisión completa; ya no se reparsea el texto TCP.
    connect(m_sensorManager->bus(), &TelemetryBus::samplePublished, this, &Widget::onSample, Qt::QueuedConnection);
    connectSession();
}

Widget::~Widget() = default;

void Widget::buildCharts(QGridLayout* grid)
{
    static const QVector<QColor> colores = {
        Qt::cyan, Qt::magenta, Qt::green,  Qt::yellow,
        Qt::red,  Qt::blue,    Qt::gray,   Qt::darkCyan,
        Qt::darkMagenta, Qt::darkYellow, Qt::darkRed, Qt::darkBlue
    };
    const QVector<ChartSpec>& specs = DashboardViewModel::charts();
    for (int i = 0; i < specs.size(); ++i) {
        auto* panel = new ChartPanel(specs[i], colores[i % colores.size()]);
        grid->addWidget(panel, specs[i].row, specs[i].column);
        m_panels << panel;
    }
}

// Servos en una rejilla de 2 filas x 3 columnas (la trama trae 4; 5 y 6 quedan "—").
void Widget::buildServos(QGridLayout* grid)
{
    auto* gridServos = new QGridLayout();
    gridServos->setContentsMargins(8, 8, 8, 8);
    gridServos->setHorizontalSpacing(24);
    gridServos->setVerticalSpacing(24);

    const int cardSize = 100;
    const int rCorner = 10;
    const int titlePt = 8;
    const int valuePt = int(6 * 1.9);

    for (int i = 0; i < 6; ++i) {
        auto* card = new QFrame();
        card->setFrameShape(QFrame::NoFrame);
        card->setStyleSheet(QString("background-color: #2c2c2c;border-radius: %1px;").arg(rCorner));
        card->setMinimumSize(cardSize, cardSize);

        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setAlignment(Qt::AlignCenter);
        cardLayout->setSpacing(4);
        cardLayout->setContentsMargins(6, 6, 6, 6);

        auto* labelTitulo = new QLabel(QString("Servo %1").arg(i + 1));
        QFont tituloFont;
        tituloFont.setPointSize(titlePt);
        tituloFont.setBold(true);
        labelTitulo->setFont(tituloFont);
        labelTitulo->setStyleSheet("color: white;");
        labelTitulo->setAlignment(Qt::AlignCenter);

        labelServos[i] = new QLabel(QStringLiteral("—"));
        QFont valorFont;
        valorFont.setPointSize(valuePt);
        valorFont.setBold(true);
        labelServos[i]->setFont(valorFont);
        labelServos[i]->setStyleSheet("color: white;");
        labelServos[i]->setAlignment(Qt::AlignCenter);

        cardLayout->addWidget(labelTitulo);
        cardLayout->addStretch(1);
        cardLayout->addWidget(labelServos[i]);
        cardLayout->addStretch(1);
        gridServos->addWidget(card, i / 3, i % 3);
    }
    for (int col = 0; col < 3; ++col) gridServos->setColumnStretch(col, 1);
    for (int row = 0; row < 2; ++row) gridServos->setRowStretch(row, 1);

    auto* servoWidget = new QWidget();
    servoWidget->setLayout(gridServos);
    grid->addWidget(servoWidget, 2, 2, 1, 2);
}

// Panel inferior: ventana de tiempo, indicadores y paquete recibido.
void Widget::buildStatusPanel(QGridLayout* grid)
{
    auto* statusBottomLayout = new QVBoxLayout();
    statusBottomLayout->setContentsMargins(5, 5, 5, 5);
    statusBottomLayout->setSpacing(5);

    auto* indicatorsLayout = new QHBoxLayout();
    indicatorsLayout->setSpacing(10);
    buildTimeWindow(indicatorsLayout);
    buildIndicators(indicatorsLayout);
    statusBottomLayout->addLayout(indicatorsLayout);

    labelRaw = new QLabel("Paquete: ...");
    labelRaw->setStyleSheet("color: #00ff00; font-size: 10px; background-color: #1a1a1a; padding: 5px; "
                            "border-radius: 4px; border: 1px solid #333;");
    labelRaw->setWordWrap(true);
    labelRaw->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    QFont mono("Consolas");
    mono.setPointSizeF(9);
    labelRaw->setFont(mono);
    statusBottomLayout->addWidget(labelRaw);

    auto* bottomWidget = new QWidget();
    bottomWidget->setLayout(statusBottomLayout);
    grid->addWidget(bottomWidget, 3, 0, 1, 4);
}

void Widget::buildTimeWindow(QHBoxLayout* row)
{
    auto* winBox = new QWidget();
    winBox->setStyleSheet("background-color: #2c2c2c; border-radius: 10px;");
    winBox->setMinimumWidth(250);
    auto* winLay = new QVBoxLayout(winBox);
    winLay->setContentsMargins(4, 2, 4, 2);
    winLay->setSpacing(2);

    winText = new QLabel(DashboardViewModel::windowLabel(0));
    winText->setAlignment(Qt::AlignCenter);
    winText->setStyleSheet("color: white; font-weight: bold; font-size: 10px;");

    winSlider = new QSlider(Qt::Horizontal);
    winSlider->setRange(0, 7);
    winSlider->setValue(7);
    winSlider->setTickPosition(QSlider::TicksBelow);
    winSlider->setTickInterval(1);
    winSlider->setStyleSheet(R"(
    QSlider::groove:horizontal {
        height: 12px; border-radius: 6px;
        background: qlineargradient(x1:0, y1:0.5, x2:1, y2:0.5, stop:0 #2ecc71, stop:0.5 #f1c40f, stop:1 #e74c3c);
    }
    QSlider::handle:horizontal {
        background: white; border: 1px solid #bbb;
        width: 18px; height: 18px; margin: -4px 0;
        border-radius: 9px;
    }
    )");
    winLay->addWidget(winText);
    winLay->addWidget(winSlider);
    row->addWidget(winBox);
    connect(winSlider, &QSlider::valueChanged, this, &Widget::onWindowChanged);
}

void Widget::buildIndicators(QHBoxLayout* row)
{
    const QStringList campos = {"Conexión", "T. Inicio", "Paracaídas", "Satélital",
                                "F. Local", "H. Local", "Puerto", "Velocidad"};
    for (int i = 0; i < campos.size(); ++i) {
        auto* card = new QFrame();
        card->setStyleSheet("background-color: #2c2c2c; border-radius: 8px;");
        card->setMinimumSize(85, 40);
        auto* cardLay = new QVBoxLayout(card);
        cardLay->setContentsMargins(2, 2, 2, 2);
        cardLay->setSpacing(0);

        auto* titulo = new QLabel(campos[i]);
        titulo->setStyleSheet("color: #aaa; font-size: 9px;");
        titulo->setAlignment(Qt::AlignCenter);

        labelStatus[i] = new QLabel(QStringLiteral("—"));
        labelStatus[i]->setStyleSheet("color: white; font-weight: bold; font-size: 10px;");
        labelStatus[i]->setAlignment(Qt::AlignCenter);
        if (i == 2)
            labelStatus[i]->setToolTip("La trama de telemetría no incluye el estado del paracaídas");

        cardLay->addWidget(titulo);
        cardLay->addWidget(labelStatus[i]);
        row->addWidget(card);
    }
    labelCom = labelStatus[6];
    labelBaud = labelStatus[7];
}

// Indicadores "Puerto" y "Velocidad" (COM-05): estado real del enlace serie.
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
    // Una ventana abierta con la adquisición ya en marcha muestra el estado actual
    // (antes quedaba en "—" hasta el siguiente cambio).
    showLink(m_sensorManager->linkState(), QString());
    labelBaud->setText(QString(" %1").arg(m_sensorManager->currentBaud()));
}

void Widget::connectSession()
{
    // Indicador "Conexión" (UI-01): tramas recibidas en el último segundo.
    m_rateTimer = new QTimer(this);
    connect(m_rateTimer, &QTimer::timeout, this, [this]() {
        labelStatus[0]->setText(DashboardViewModel::rateText(m_tramasEnSegundo, modoArchivo_));
        m_tramasEnSegundo = 0;
    });
    m_rateTimer->start(1000);

    // "T. Inicio": hora de la primera muestra de la sesión, que lleva el
    // SessionClock de WindowManager (ARQ-02: no depende de esta ventana).
    connect(m_wm->sessionClock(), &SessionClock::started, this, [this](const QDateTime& inicio) {
        labelStatus[1]->setText(inicio.time().toString("hh:mm:ss"));
    });
    connect(m_wm, &WindowManager::dataResetRequested, this, &Widget::resetCharts);
    connect(m_wm, &WindowManager::modoArchivoChanged, this, &Widget::onFileMode);
}

void Widget::onSample(const SensorData& sample)
{
    // Solo la línea de tiempo actual: en modo archivo, las muestras reproducidas;
    // en vivo, las recibidas. Una muestra que quedó en cola al cambiar de modo no
    // se mezcla con la otra (DAT-13, DAT-16).
    if (sample.replayed != m_wm->modoArchivo())
        return;
    const DashboardViewModel::SampleUpdate update = m_model.onSample(sample);
    for (const DashboardViewModel::ChartUpdate& c : update.charts)
        m_panels[c.chart]->addPoint(c, windowSec);
    for (int i = 0; i < update.servos.size(); ++i)
        labelServos[i]->setText(update.servos[i]);

    // UI-01: solo información medida (antes "Estable: 3", "Inicializado" y "N/A"
    // fijos). "Paracaídas" no viaja en la trama: "—".
    ++m_tramasEnSegundo;
    labelStatus[3]->setText(update.gpsDate);
    labelStatus[4]->setText(QDate::currentDate().toString("dd-MM-yy"));
    labelStatus[5]->setText(QTime::currentTime().toString("hh:mm:ss"));
    labelRaw->setText(update.packet);   // el texto que reciben los clientes TCP
    // La grabación (REC) no pasa por esta ventana: WindowManager recibe las
    // muestras de SensorManager con precisión completa (DAT-11).
}

void Widget::onWindowChanged(int sliderPosition)
{
    windowSec = DashboardViewModel::windowSecondsAt(sliderPosition);
    winText->setText(DashboardViewModel::windowLabel(windowSec));
    for (ChartPanel* panel : std::as_const(m_panels))
        panel->reframe(windowSec);   // reencuadra sin eliminar datos
}

void Widget::onFileMode(bool enabled, const QString& fileName)
{
    modoArchivo_ = enabled;
    if (enabled) {
        labelCom->setText(" No aplica");
        labelCom->setProperty("fileMode", true);
        labelBaud->setText(" No aplica");
        labelBaud->setProperty("fileMode", true);
        setWindowTitle(QString("FRECCIA_XAE - Gráficas 2D (CSV: %1)").arg(fileName));
    } else {
        labelCom->setProperty("fileMode", false);
        labelCom->setText("...");
        labelBaud->setProperty("fileMode", false);
        labelBaud->setText("...");
        setWindowTitle("FRECCIA_XAE - Gráficas 2D");
    }
}

void Widget::resetCharts()
{
    for (ChartPanel* panel : std::as_const(m_panels))
        panel->clear();
    for (int i = 0; i < 6; ++i)
        labelStatus[i]->setText(QStringLiteral("—"));
    m_tramasEnSegundo = 0;
    labelRaw->setText("Paquete: ...");
    for (QLabel* servo : labelServos)
        servo->setText(QStringLiteral("—"));
    m_model.reset();   // la siguiente muestra vuelve a t = 0

    if (m_wm->graph3D())
        m_wm->graph3D()->resetData();
}
