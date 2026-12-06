#include "Graph3DWindow.h"
#include "core/telemetry/SensorData.h"
#include "core/bus/TelemetryBus.h"
#include "WindowManager.h"
#include "VideoSubsystem.h"

#include <QApplication>
#include <QMouseEvent>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <QGridLayout>
#include <QtDataVisualization/Q3DCamera>
#include <QtDataVisualization/Q3DScene>
#include <QtDataVisualization/Q3DTheme>
#include <QtDataVisualization/Q3DScatter>
#include <QtDataVisualization/QScatter3DSeries>
#include <QtDataVisualization/QScatterDataProxy>
#include <QtDataVisualization/QScatterDataItem>

// ---------------------------------------------------------------------------
// Imagen en imagen
// ---------------------------------------------------------------------------

PiPContainer::PiPContainer(QWidget* parent) : QFrame(parent)
{
    setObjectName("pipContainer");
    setFrameShape(QFrame::NoFrame);
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(2, 2, 2, 2);
    m_layout->setSpacing(2);
    setStyleSheet("#pipContainer { background-color: rgba(0, 0, 0, 150); border: 1px solid #555; border-radius: 4px; }");
    setToolTip("Arrastra para mover. Clic derecho para posiciones rápidas.");
    // Si la ventana se achica, el recuadro no se queda fuera de la vista.
    if (parent)
        parent->installEventFilter(this);
}

void PiPContainer::addThumbnail(QWidget* w)
{
    m_layout->addWidget(w);
    w->installEventFilter(this);
}

void PiPContainer::clearThumbnails()
{
    while (QLayoutItem* item = m_layout->takeAt(0)) {
        if (QWidget* w = item->widget())
            w->removeEventFilter(this);
        delete item;
    }
}

void PiPContainer::place(const QPoint& topLeft)
{
    adjustSize();
    move(clamped(topLeft));
}

QPoint PiPContainer::clamped(const QPoint& topLeft) const
{
    if (!parentWidget())
        return topLeft;
    const QRect area = parentWidget()->rect();
    const int x = std::max(0, std::min(topLeft.x(), area.width() - width()));
    const int y = std::max(0, std::min(topLeft.y(), area.height() - height()));
    return {x, y};
}

void PiPContainer::startPress(const QPoint& globalPos)
{
    m_pressed = true;
    m_dragging = false;
    m_pressGlobal = globalPos;
    m_dragOffset = globalPos - pos();
}

void PiPContainer::setDocked(bool docked)
{
    m_docked = docked;
    m_pressed = m_dragging = false;
    setToolTip(docked ? QString() : QStringLiteral("Arrastra para mover. Clic derecho para posiciones rápidas."));
}

bool PiPContainer::dragTo(const QPoint& globalPos)
{
    if (!m_pressed || m_docked)
        return false;
    if (!m_dragging && (globalPos - m_pressGlobal).manhattanLength() >= QApplication::startDragDistance())
        m_dragging = true;
    if (m_dragging)
        move(clamped(globalPos - m_dragOffset));
    return m_dragging;
}

bool PiPContainer::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget()) {
        if (event->type() == QEvent::Resize && isVisible() && !m_docked)
            move(clamped(pos()));
        return QFrame::eventFilter(watched, event);
    }
    // Eventos de una miniatura: un arrastre mueve el recuadro y no cuenta como
    // clic (antes, arrastrar desde una miniatura cambiaba de cámara y el
    // recuadro solo se podía mover desde su borde de 2 px).
    auto* me = static_cast<QMouseEvent*>(event);
    switch (event->type()) {
    case QEvent::MouseButtonPress:
        if (me->button() == Qt::LeftButton)
            startPress(me->globalPosition().toPoint());
        else if (me->button() == Qt::RightButton && !m_docked) {
            showContextMenu(me->globalPosition().toPoint());
            return true;
        }
        break;
    case QEvent::MouseMove:
        if ((me->buttons() & Qt::LeftButton) && dragTo(me->globalPosition().toPoint()))
            return true;
        break;
    case QEvent::MouseButtonRelease:
        if (me->button() == Qt::LeftButton) {
            const bool wasDrag = m_dragging;
            m_pressed = m_dragging = false;
            if (wasDrag)
                return true;   // la miniatura no recibe el clic
        }
        break;
    default:
        break;
    }
    return QFrame::eventFilter(watched, event);
}

void PiPContainer::mousePressEvent(QMouseEvent* event)
{
    if (m_docked)
        return;
    if (event->button() == Qt::LeftButton) {
        startPress(event->globalPosition().toPoint());
        m_dragging = true;   // desde el borde siempre es arrastre
        event->accept();
    } else if (event->button() == Qt::RightButton) {
        showContextMenu(event->globalPosition().toPoint());
    }
}

void PiPContainer::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons() & Qt::LeftButton) {
        dragTo(event->globalPosition().toPoint());
        event->accept();
    }
}

void PiPContainer::mouseReleaseEvent(QMouseEvent* event)
{
    m_pressed = m_dragging = false;
    event->accept();
}

void PiPContainer::showContextMenu(const QPoint& globalPos)
{
    // Sin estilo propio: el menú toma el del tema (antes, gris oscuro fijo
    // también con el tema claro).
    QMenu menu(this);
    QAction* tl = menu.addAction("Arriba izquierda");
    QAction* tr = menu.addAction("Arriba derecha");
    QAction* bl = menu.addAction("Abajo izquierda");
    QAction* br = menu.addAction("Abajo derecha");
    QAction* chosen = menu.exec(globalPos);
    if (!chosen || !parentWidget())
        return;
    const int m = 10;
    const int right = parentWidget()->width() - width() - m;
    const int bottom = parentWidget()->height() - height() - m;
    if (chosen == tl) move(clamped({m, m}));
    else if (chosen == tr) move(clamped({right, m}));
    else if (chosen == bl) move(clamped({m, bottom}));
    else if (chosen == br) move(clamped({right, bottom}));
}

// ---------------------------------------------------------------------------
// Ventana
// ---------------------------------------------------------------------------

namespace {
// Tamaño mínimo de la vista 3D en la rejilla. Con 460×500 (antes) la ventana
// pedía 1082×540 lógicos, al límite de una pantalla de 1366×768 al 125 %
// (1093×545 útiles); con 300×240 pide 922×288. Con la ventana grande no cambia
// nada: las dos columnas se reparten el ancho por igual.
const QSize kMinTrajectory(300, 240);
const QSize kThumbnail(150, 110);
}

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
    // Todo el alto sobrante es para las vistas: sin factor, la barra superior
    // se repartía el alto con ellas y con la trayectoria a pantalla completa
    // quedaba a media ventana.
    globalLayout->addWidget(m_centralWidget, 1);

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

    // Sobre el área de las vistas, no sobre la barra superior (antes la tapaba).
    m_pipContainer = new PiPContainer(m_centralWidget);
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
    theme->setColorStyle(Q3DTheme::ColorStyleUniform);
    // Vista en perspectiva desde arriba (antes, de frente y casi a ras: los
    // rótulos de Este y Norte se veían de canto y no se podían leer).
    scatterGraph->scene()->activeCamera()->setCameraPreset(Q3DCamera::CameraPresetIsometricRightHigh);
    scatterGraph->setShadowQuality(QAbstract3DGraph::ShadowQualityNone);

    scatterGraph->axisX()->setTitle("Este (m)");
    scatterGraph->axisY()->setTitle("Tiempo (s)");
    scatterGraph->axisZ()->setTitle("Norte (m)");
    scatterGraph->axisX()->setLabelFormat("%.0f");
    scatterGraph->axisY()->setLabelFormat("%.1f");
    scatterGraph->axisZ()->setLabelFormat("%.0f");
    for (QValue3DAxis* axis : {scatterGraph->axisX(), scatterGraph->axisY(), scatterGraph->axisZ()}) {
        axis->setTitleVisible(true);
        axis->setTitleFixed(false);        // títulos y rótulos de cara a la cámara al girar
        axis->setLabelAutoRotation(90.0f);
    }
    // Sin invertir ningún eje: Este a la derecha y Norte hacia el fondo, como
    // en un mapa (invertir el Norte daba una imagen en espejo).
    // Este y Norte con la misma escala (se fijan en refreshTrajectory); el tiempo, automático.
    scatterGraph->axisX()->setAutoAdjustRange(false);
    scatterGraph->axisZ()->setAutoAdjustRange(false);
    scatterGraph->axisX()->setRange(-5.0f, 5.0f);
    scatterGraph->axisZ()->setRange(-5.0f, 5.0f);

    createSeries();
    applyTheme(m_wm->themeMode());
    connect(m_wm, &WindowManager::themeChanged, this, &Graph3DWindow::applyTheme);

    container3D = QWidget::createWindowContainer(scatterGraph);
    container3D->setMinimumSize(kMinTrajectory);
    container3D->setAutoFillBackground(true);
    // El doble clic llega a la ventana 3D, no al contenedor: antes el filtro
    // estaba en el contenedor y el doble clic no hacía nada.
    scatterGraph->installEventFilter(this);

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
        // rand(), incluso sin video. Las tarjetas de cámara muestran ahora los
        // fps y la resolución medidos de los frames recibidos.

        // Sin posición válida (dato ausente o fuera de rango) no se dibuja ningún
        // punto: antes se dibujaba en (0, 0).
        const double lat = d.numeric(SensorField::Latitude);
        const double lon = d.numeric(SensorField::Longitude);
        const double t = m_timeline.secondsFor(d);
        if (!std::isfinite(lat) || !std::isfinite(lon))
            return;
        // Metros desde la primera posición válida de la sesión (antes, grados).
        if (!m_origin)
            m_origin.emplace(lat, lon);
        const LocalTangentPlane::Enu p = m_origin->toEnu(lat, lon);
        if (m_trajectory.received() == 0) {
            m_eastMin = m_eastMax = p.east;
            m_northMin = m_northMax = p.north;
        } else {
            m_eastMin = std::min(m_eastMin, p.east);
            m_eastMax = std::max(m_eastMax, p.east);
            m_northMin = std::min(m_northMin, p.north);
            m_northMax = std::max(m_northMax, p.north);
        }
        if (m_trajectory.push({float(p.east), float(t), float(p.north)}) == TrajectoryBuffer::Change::Compacted)
            m_reloadAll = true;
        if (!m_refreshTimer->isActive())
            m_refreshTimer->start();   // como mucho 10 veces por segundo
    });

    connect(m_wm, &WindowManager::dataResetRequested, this, &Graph3DWindow::resetData);
}

// Series de la trayectoria (azul del tema) y de la estela (rojo), con los
// colores del tema actual: antes, tras «Reiniciar» la trayectoria volvía a un
// azul fijo distinto del tema.
void Graph3DWindow::createSeries()
{
    mainSeries = new QScatter3DSeries();
    trailSeries = new QScatter3DSeries();
    mainSeries->setItemSize(0.2f);
    trailSeries->setItemSize(0.5f);
    mainSeries->setBaseColor(Theme::familyColor(m_wm->themeMode(), Theme::Family::Gnss));
    trailSeries->setBaseColor(Qt::red);
    // Al pulsar un punto se ve su posición y su tiempo.
    mainSeries->setItemLabelFormat("Este @xLabel m · Norte @zLabel m · @yLabel s");
    trailSeries->setItemLabelFormat("Este @xLabel m · Norte @zLabel m · @yLabel s");
    scatterGraph->addSeries(mainSeries);
    scatterGraph->addSeries(trailSeries);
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
    // Antes del primer cuadro OpenGL se ve el fondo del contenedor: era blanco fijo.
    if (container3D) {
        QPalette pal = container3D->palette();
        pal.setColor(QPalette::Window, p.bg);
        container3D->setPalette(pal);
    }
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
    trailSeries->dataProxy()->resetArray(trailArray);

    if (m_trajectory.received() > 0) {
        const HorizontalRanges r = equalScaleRanges(m_eastMin, m_eastMax, m_northMin, m_northMax);
        scatterGraph->axisX()->setRange(r.eastMin, r.eastMax);
        scatterGraph->axisZ()->setRange(r.northMin, r.northMax);
    }
}

void Graph3DWindow::resetData()
{
    m_trajectory.clear();
    m_synced = 0;
    m_reloadAll = false;
    if (m_refreshTimer)
        m_refreshTimer->stop();
    m_timeline.reset();
    m_origin.reset();
    m_eastMin = m_eastMax = m_northMin = m_northMax = 0.0;

    if (mainSeries) { scatterGraph->removeSeries(mainSeries); delete mainSeries; mainSeries = nullptr; }
    if (trailSeries){ scatterGraph->removeSeries(trailSeries); delete trailSeries; trailSeries = nullptr; }
    createSeries();

    scatterGraph->axisX()->setRange(-5.0f, 5.0f);
    scatterGraph->axisZ()->setRange(-5.0f, 5.0f);
    scatterGraph->axisY()->setAutoAdjustRange(true);
}

// La vista 3D escala con el ancho: en una ventana más ancha que alta (la
// trayectoria a pantalla completa) el suelo quedaba cortado por abajo. Se aleja
// la cámara en proporción. Al cambiar el tamaño se pierde el zoom de la rueda.
void Graph3DWindow::fitCamera()
{
    if (!scatterGraph || scatterGraph->width() <= 0)
        return;
    const double ratio = double(scatterGraph->height()) / scatterGraph->width();
    scatterGraph->scene()->activeCamera()->setZoomLevel(float(100.0 * std::min(1.0, 1.5 * ratio)));
}

bool Graph3DWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == scatterGraph && event->type() == QEvent::Resize)
        fitCamera();
    if (watched == scatterGraph && event->type() == QEvent::MouseButtonDblClick) {
        m_maximizeMode = m_maximizeMode == Graph3D ? Grid : Graph3D;
        // Después de este evento: cambiar la geometría de la ventana 3D mientras
        // ella misma procesa el doble clic la dejaba en su sitio anterior (con
        // la imagen desplazada).
        QMetaObject::invokeMethod(this, &Graph3DWindow::applyLayout, Qt::QueuedConnection);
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
    // 1. Quitar todo de los layouts
    mainLayout->removeWidget(containerGeneral2D);
    mainLayout->removeWidget(container3D);
    for (CameraWidget* cam : m_cameras) {
        m_camLayout->removeWidget(cam);
        mainLayout->removeWidget(cam);
    }
    mainLayout->removeWidget(m_pipContainer);
    m_pipContainer->clearThumbnails();
    m_pipContainer->setDocked(false);
    m_pipContainer->hide();

    // 2. Visibilidad y tamaños por defecto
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
    mainLayout->setRowStretch(0, 1);
    mainLayout->setRowStretch(1, 0);

    // 3. Disposición según el modo
    switch (m_maximizeMode) {
        case Grid:
            mainLayout->addWidget(containerGeneral2D, 0, 0);
            mainLayout->addWidget(container3D, 0, 1);
            m_camLayout->addWidget(m_camera1, 0, 0);
            m_camLayout->addWidget(m_camera2, 1, 0);
            m_camLayout->addWidget(m_camera3, 0, 1);
            m_camLayout->addWidget(m_camera4, 1, 1);
            container3D->setMinimumSize(kMinTrajectory);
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

            // La cámara elegida ocupa toda el área
            mainLayout->addWidget(mainCam, 0, 0, 1, 2);
            mainCam->show();
            containerGeneral2D->hide();
            container3D->hide();

            // Las demás, en miniatura
            for (CameraWidget* cam : m_cameras) {
                if (cam == mainCam) continue;
                cam->setCompactMode(true);
                cam->setFixedSize(kThumbnail);
                m_pipContainer->addThumbnail(cam);
                cam->show();
            }
            m_pipContainer->show();
            m_pipContainer->raise();
            m_pipContainer->place({20, 20});
            break;
        }

        case Graph3D:
            // La trayectoria ocupa el área y las cuatro cámaras van en miniatura
            // en una franja encima. No flotan sobre ella: la vista 3D es una
            // ventana nativa y lo que se le superpone queda debajo; hacer nativo
            // el recuadro lo arreglaba pero retrasaba más de 1,5 s el cambio de módulo
            // en la ventana principal.
            containerGeneral2D->hide();
            for (CameraWidget* cam : m_cameras) {
                cam->setCompactMode(true);
                cam->setFixedSize(kThumbnail);
                m_pipContainer->addThumbnail(cam);
                cam->show();
            }
            m_pipContainer->setDocked(true);
            m_pipContainer->adjustSize();
            mainLayout->addWidget(m_pipContainer, 0, 0, 1, 2, Qt::AlignLeft);
            mainLayout->addWidget(container3D, 1, 0, 1, 2);
            mainLayout->setRowStretch(0, 0);
            mainLayout->setRowStretch(1, 1);
            m_pipContainer->show();
            break;
    }
}
