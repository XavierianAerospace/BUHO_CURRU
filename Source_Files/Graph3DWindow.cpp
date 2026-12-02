#include "Graph3DWindow.h"
#include "core/telemetry/SensorData.h"
#include "core/bus/TelemetryBus.h"
#include "WindowManager.h"
#include "VideoSubsystem.h"

#include <QVBoxLayout>
#include <cmath>
#include <cstdlib>
#include <QGridLayout>
#include <QtDataVisualization/Q3DTheme>
#include <QtDataVisualization/Q3DScatter>
#include <QtDataVisualization/QScatter3DSeries>
#include <QtDataVisualization/QScatterDataProxy>
#include <QtDataVisualization/QScatterDataItem>


Graph3DWindow::Graph3DWindow(WindowManager* windows, QWidget* parent)
    : QWidget(parent), m_wm(windows), m_sensorManager(windows->sensorManager()) {
    setWindowIcon(QIcon(":/assets/logo_xae.png"));
    setWindowTitle("FRECCIA_XAE - Trayectoria 3D y cámaras");   // UI-05: no hay mapa OSM
    m_wm->registerGraph3D(this);

    QVBoxLayout* globalLayout = new QVBoxLayout(this);
    globalLayout->setContentsMargins(0, 0, 0, 0);
    globalLayout->setSpacing(0);

    // Dentro de la ventana principal sus controles están en la cabecera y los menús.
    if (!m_wm->shell()) {
        m_topToolbar = new TopToolbar(m_wm, this);
        globalLayout->addWidget(m_topToolbar);
    }

    m_centralWidget = new QWidget();
    mainLayout = new QGridLayout(m_centralWidget);
    mainLayout->setSpacing(4);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    globalLayout->addWidget(m_centralWidget);

    this->setAttribute(Qt::WA_DeleteOnClose);

    // === Cámaras ===
    containerGeneral2D = new QWidget();
    m_camLayout = new QGridLayout(containerGeneral2D);
    m_camLayout->setContentsMargins(0, 0, 0, 0);
    m_camLayout->setSpacing(4);

    m_camera1 = new CameraWidget("Cámara Principal", containerGeneral2D);
    m_camera2 = new CameraWidget("Cámara Secundaria", containerGeneral2D);
    m_camera3 = new CameraWidget("Cámara Montaje", containerGeneral2D);
    m_camera4 = new CameraWidget("Cámara Cielo", containerGeneral2D);

    m_camLayout->addWidget(m_camera1, 0, 0);
    m_camLayout->addWidget(m_camera2, 1, 0);
    m_camLayout->addWidget(m_camera3, 0, 1);
    m_camLayout->addWidget(m_camera4, 1, 1);

    m_cameras << m_camera1 << m_camera2 << m_camera3 << m_camera4;

    m_pipContainer = new PiPContainer(this);
    m_pipContainer->hide();

    for (CameraWidget* cam : m_cameras) {
        connect(cam, &CameraWidget::clicked, this, &Graph3DWindow::toggleCameraMaximize);
    }

    // === Video: subsistema creado por la raíz de composición ===
    VideoSubsystem* video = m_wm->videoSubsystem();
    if (video) connect(video, &VideoSubsystem::frameReady, this, [=](int camId, const QImage& frame) {
        if (camId == 1 && m_camera1) m_camera1->setFrame(frame);
        if (camId == 2 && m_camera2) m_camera2->setFrame(frame);
        if (camId == 3 && m_camera3) m_camera3->setFrame(frame);
        if (camId == 4 && m_camera4) m_camera4->setFrame(frame);
    });

    // Iniciar canales independientes. Puertos de la configuración (COM-06):
    // por defecto 5600–5603.
    if (video) {
        const QList<quint16> ports = video->ports();
        for (int i = 0; i < ports.size() && i < 4; ++i)
            video->start(i + 1, ports[i]);
    }

    // === Gráfico 3D ===
    scatterGraph = new Q3DScatter();
    auto theme = scatterGraph->activeTheme();
    theme->setType(Q3DTheme::ThemeRetro);
    theme->setBackgroundColor(Qt::black);
    theme->setLabelTextColor(Qt::white);
    theme->setGridLineColor(Qt::gray);
    theme->setColorStyle(Q3DTheme::ColorStyleUniform);

    mainSeries = new QScatter3DSeries();
    trailSeries = new QScatter3DSeries();
    mainSeries->setItemSize(0.2f);
    trailSeries->setItemSize(0.5f);
    mainSeries->setBaseColor(Qt::blue);
    trailSeries->setBaseColor(Qt::red);

    scatterGraph->addSeries(mainSeries);
    scatterGraph->addSeries(trailSeries);

    scatterGraph->axisX()->setTitle("Longitud");
    scatterGraph->axisY()->setTitle("Tiempo (s)");
    applyTheme(m_wm->themeMode());
    connect(m_wm, &WindowManager::themeChanged, this, &Graph3DWindow::applyTheme);
    scatterGraph->axisZ()->setTitle("Latitud");
    scatterGraph->axisX()->setTitleVisible(true);
    scatterGraph->axisY()->setTitleVisible(true);
    scatterGraph->axisZ()->setTitleVisible(true);

    container3D = QWidget::createWindowContainer(scatterGraph);
    container3D->setMinimumSize(QSize(460, 500));
    container3D->installEventFilter(this);
    container3D->setAutoFillBackground(true);
    QPalette pal = container3D->palette();
    pal.setColor(QPalette::Window, Qt::white);
    container3D->setPalette(pal);

    // === Layout general ===
    mainLayout->addWidget(containerGeneral2D, 0, 0);
    mainLayout->addWidget(container3D,         0, 1);
    mainLayout->setColumnStretch(0, 1);
    mainLayout->setColumnStretch(1, 1);

    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(100);
    connect(m_refreshTimer, &QTimer::timeout, this, &Graph3DWindow::refreshTrajectory);

    // === Suscripción al bus de telemetría (Etapa 2, REN-04): muestra tipada ===
    connect(m_sensorManager->bus(), &TelemetryBus::samplePublished, this, [=](const SensorData& d) {
        if (d.replayed != m_wm->modoArchivo())
            return;   // solo la línea de tiempo actual (vivo o archivo)

        // UI-01: aquí se mostraba una "calidad" de imagen y de señal generada con
        // rand(), incluso sin video. No existe una medición real de esas métricas,
        // así que las tarjetas de cámara conservan su "--%" (CameraWidget) hasta
        // que el subsistema de video las proporcione.

        // Sin posición válida (dato ausente o fuera de rango) no se dibuja ningún
        // punto: antes se dibujaba en (0, 0).
        const double lat = d.numeric(SensorField::Latitude);
        const double lon = d.numeric(SensorField::Longitude);
        const double t = m_timeline.secondsFor(d);
        if (!std::isfinite(lat) || !std::isfinite(lon))
            return;
        if (m_trajectory.push({float(lon), float(t), float(lat)}) == TrajectoryBuffer::Change::Compacted)
            m_reloadAll = true;
        if (!m_refreshTimer->isActive())
            m_refreshTimer->start();   // como mucho 10 veces por segundo
    });

    connect(m_wm, &WindowManager::dataResetRequested, this, &Graph3DWindow::resetData);
}

void Graph3DWindow::applyTheme(Theme::Mode mode)
{
    const Theme::Palette& p = Theme::palette(mode);
    Q3DTheme* theme = scatterGraph->activeTheme();
    theme->setBackgroundColor(p.surface);
    theme->setWindowColor(p.bg);
    theme->setLabelTextColor(p.text);
    theme->setLabelBackgroundColor(p.surface2);
    theme->setGridLineColor(p.border);
    if (mainSeries)
        mainSeries->setBaseColor(Theme::familyColor(mode, Theme::Family::Gnss));
}

// Carga en la vista lo nuevo de la trayectoria: los puntos añadidos desde el
// último refresco (o todos si se compactó) y la estela de las dos últimas.
void Graph3DWindow::refreshTrajectory()
{
    if (!mainSeries || !trailSeries)
        return;
    const auto toVector = [](const TrajectoryBuffer::Point& p) { return QVector3D(p.x, p.y, p.z); };
    const QVector<TrajectoryBuffer::Point>& points = m_trajectory.points();
    if (m_reloadAll || m_synced > points.size()) {
        auto* all = new QScatterDataArray();
        all->resize(points.size());
        for (int i = 0; i < points.size(); ++i)
            (*all)[i].setPosition(toVector(points[i]));
        mainSeries->dataProxy()->resetArray(all);
        m_synced = int(points.size());
        m_reloadAll = false;
    } else if (m_synced < points.size()) {
        QScatterDataArray added;
        added.resize(points.size() - m_synced);
        for (int i = m_synced; i < points.size(); ++i)
            added[i - m_synced].setPosition(toVector(points[i]));
        mainSeries->dataProxy()->addItems(added);
        m_synced = int(points.size());
    }
    const QVector<TrajectoryBuffer::Point>& trail = m_trajectory.trail();
    auto* trailArray = new QScatterDataArray();
    trailArray->resize(trail.size());
    for (int i = 0; i < trail.size(); ++i)
        (*trailArray)[i].setPosition(toVector(trail[i]));
    trailSeries->setBaseColor(Qt::red);   // antes: el color del último punto de la estela, rojo
    trailSeries->dataProxy()->resetArray(trailArray);
}

void Graph3DWindow::resetData()
{
    m_trajectory.clear();
    m_synced = 0;
    m_reloadAll = false;
    if (m_refreshTimer)
        m_refreshTimer->stop();
    m_timeline.reset();

    if (mainSeries) { scatterGraph->removeSeries(mainSeries); delete mainSeries; mainSeries = nullptr; }
    if (trailSeries){ scatterGraph->removeSeries(trailSeries); delete trailSeries; trailSeries = nullptr; }

    mainSeries  = new QScatter3DSeries();
    trailSeries = new QScatter3DSeries();
    mainSeries->setItemSize(0.2f);
    trailSeries->setItemSize(0.5f);
    mainSeries->setBaseColor(Qt::blue);
    trailSeries->setBaseColor(Qt::red);

    scatterGraph->addSeries(mainSeries);
    scatterGraph->addSeries(trailSeries);

    mainSeries->dataProxy()->resetArray(new QScatterDataArray());
    trailSeries->dataProxy()->resetArray(new QScatterDataArray());

    if (scatterGraph) {
        scatterGraph->axisX()->setAutoAdjustRange(true);
        scatterGraph->axisY()->setAutoAdjustRange(true);
        scatterGraph->axisZ()->setAutoAdjustRange(true);
    }
}

bool Graph3DWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == container3D && event->type() == QEvent::MouseButtonDblClick) {
        if (m_maximizeMode == Graph3D) m_maximizeMode = Grid;
        else m_maximizeMode = Graph3D;
        applyLayout();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void Graph3DWindow::toggleCameraMaximize(CameraWidget* clickedCamera) {
    if (clickedCamera == m_camera1) {
        if (m_maximizeMode == Cam1) m_maximizeMode = Grid;
        else m_maximizeMode = Cam1;
    } else if (clickedCamera == m_camera2) {
        if (m_maximizeMode == Cam2) m_maximizeMode = Grid;
        else m_maximizeMode = Cam2;
    } else if (clickedCamera == m_camera3) {
        if (m_maximizeMode == Cam3) m_maximizeMode = Grid;
        else m_maximizeMode = Cam3;
    } else if (clickedCamera == m_camera4) {
        if (m_maximizeMode == Cam4) m_maximizeMode = Grid;
        else m_maximizeMode = Cam4;
    }
    applyLayout();
}

void Graph3DWindow::applyLayout() {
    // 1. Clear everything from layouts
    mainLayout->removeWidget(containerGeneral2D);
    mainLayout->removeWidget(container3D);
    m_camLayout->removeWidget(m_camera1);
    m_camLayout->removeWidget(m_camera2);
    m_camLayout->removeWidget(m_camera3);
    m_camLayout->removeWidget(m_camera4);

    while (m_pipContainer->layout()->count() > 0) {
        m_pipContainer->layout()->takeAt(0);
    }
    m_pipContainer->hide();

    // 2. Reset visibility and size constraints
    containerGeneral2D->show();
    containerGeneral2D->setMinimumSize(0, 0);
    containerGeneral2D->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

    container3D->show();
    for (CameraWidget* cam : m_cameras) {
        cam->show();
        cam->setCompactMode(false);
        cam->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        cam->setMinimumSize(0, 0);
        cam->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    }
    container3D->setMinimumSize(0, 0);
    container3D->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

    mainLayout->setColumnStretch(0, 1);
    mainLayout->setColumnStretch(1, 1);

    // 3. Apply layout based on mode
    switch (m_maximizeMode) {
        case Grid:
            mainLayout->addWidget(containerGeneral2D, 0, 0);
            mainLayout->addWidget(container3D, 0, 1);
            m_camLayout->addWidget(m_camera1, 0, 0);
            m_camLayout->addWidget(m_camera2, 1, 0);
            m_camLayout->addWidget(m_camera3, 0, 1);
            m_camLayout->addWidget(m_camera4, 1, 1);
            container3D->setMinimumSize(460, 500);
            break;

        case Cam1:
        case Cam2:
        case Cam3:
        case Cam4: {
            CameraWidget* mainCam = nullptr;
            if (m_maximizeMode == Cam1)      mainCam = m_camera1;
            else if (m_maximizeMode == Cam2) mainCam = m_camera2;
            else if (m_maximizeMode == Cam3) mainCam = m_camera3;
            else if (m_maximizeMode == Cam4) mainCam = m_camera4;

            // Full screen camera
            mainLayout->addWidget(mainCam, 0, 0, 1, 2);
            mainCam->show();
            containerGeneral2D->hide();
            container3D->hide();

            // Others in PiP row
            m_pipContainer->show();
            m_pipContainer->raise();
            m_pipContainer->setGeometry(20, 20, 480, 130);

            for (CameraWidget* cam : m_cameras) {
                if (cam == mainCam) continue;
                cam->setCompactMode(true);
                cam->setFixedSize(150, 110);
                m_pipContainer->layout()->addWidget(cam);
            }
            break;
        }

        case Graph3D:
            // 3D Graph spans the whole window area
            mainLayout->addWidget(container3D, 0, 0, 1, 2);
            containerGeneral2D->hide();

            // All cameras in PiP row
            m_pipContainer->show();
            m_pipContainer->raise();
            m_pipContainer->setGeometry(20, 20, 640, 130);

            for (CameraWidget* cam : m_cameras) {
                cam->setCompactMode(true);
                cam->setFixedSize(150, 110);
                m_pipContainer->layout()->addWidget(cam);
            }
            break;
    }
}
