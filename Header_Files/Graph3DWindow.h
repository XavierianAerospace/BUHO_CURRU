#ifndef GRAPH3DWINDOW_H
#define GRAPH3DWINDOW_H

#include "Theme.h"
#include "core/view/TrajectoryBuffer.h"
#include "core/view/LocalTangentPlane.h"
#include "GeoAxisFormatter.h"
#include <QTimer>
#include "core/session/Timeline.h"
#include "SensorManager.h"
#include "TopToolbar.h"
#include "CameraWidget.h"

// Qt Widgets y Layouts
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QTimer>
#include <QPushButton>
#include <QVector3D>
#include <QList>
#include <QMenu>
#include <QAction>
#include <QFrame>
#include <QElapsedTimer>

#include <memory>
#include <optional>

#include <QTemporaryDir>
class QCustom3DItem;

// Qt Data Visualization
#include <QtDataVisualization/Q3DScatter>
#include <QtDataVisualization/QScatter3DSeries>
#include <QtDataVisualization/QScatterDataProxy>
#include <QtDataVisualization/QScatterDataItem>
#include <QGridLayout>

#include <QCoreApplication>

class WindowManager;

// Contenedor flotante de las miniaturas de cámara (imagen en imagen): se
// arrastra con el ratón, también desde una miniatura (un clic sin arrastrar
// sigue cambiando de cámara), no sale del área de la ventana y el clic derecho
// ofrece posiciones rápidas. Con la trayectoria a pantalla completa va fijo en
// una franja encima de ella (véase Graph3DWindow::applyLayout).
class PiPContainer : public QFrame {
    Q_OBJECT
public:
    explicit PiPContainer(QWidget* parent = nullptr);
    QHBoxLayout* layout() { return m_layout; }
    // Las miniaturas pasan sus eventos de ratón por aquí para poder arrastrar.
    void addThumbnail(QWidget* w);
    void clearThumbnails();
    // Coloca el recuadro dentro del área visible (esquina superior izquierda por defecto).
    void place(const QPoint& topLeft);
    // En una franja del layout (trayectoria a pantalla completa): no se arrastra.
    void setDocked(bool docked);
    bool isDocked() const { return m_docked; }
    // Ratón sobre una miniatura (también la trayectoria, que es otra ventana y
    // reenvía sus eventos): true si se consume (arrastre).
    bool thumbnailMouse(QEvent* event);
    bool isDragging() const { return m_dragging; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    void startPress(const QPoint& globalPos);
    bool dragTo(const QPoint& globalPos);   // true si ya es un arrastre
    void showContextMenu(const QPoint& globalPos);
    QPoint clamped(const QPoint& topLeft) const;

    QHBoxLayout* m_layout;
    bool m_pressed = false;
    bool m_dragging = false;
    bool m_docked = false;
    QPoint m_pressGlobal;
    QPoint m_dragOffset;
};

// Módulo Trayectoria («Pantalla 3D»): las cuatro cámaras (rejilla 2×2, modo
// foco e imagen en imagen) a la izquierda y la trayectoria 3D a la derecha
// (Q3DScatter): longitud, latitud y altura (AltDiff). Por dentro, Este y Norte
// en metros desde la primera posición válida de la sesión, con la misma escala;
// los ejes se rotulan en grados. El cohete (modelo CAD) va con la punta en la
// última posición y la cola en la penúltima; el tiempo de cada punto se ve al
// seleccionarlo. Se carga por partes
// desde un TrajectoryBuffer. Doble clic en la trayectoria: a pantalla completa.
class Graph3DWindow : public QWidget {
    Q_OBJECT

public:
    // Etapa 2: recibe el coordinador de la aplicación por constructor (antes
    // usaba los singletons WindowManager y VideoSubsystem).
    explicit Graph3DWindow(WindowManager* windows, QWidget* parent = nullptr);

    // Para las pruebas: qué ocupa la ventana y la vista 3D.
    enum MaximizeMode { Grid, Cam1, Cam2, Cam3, Cam4, Graph3D };
    MaximizeMode maximizeMode() const { return m_maximizeMode; }
    Q3DScatter* scatter() const { return scatterGraph; }
    QWidget* trajectoryContainer() const { return container3D; }
    QWidget* camerasContainer() const { return containerGeneral2D; }
    PiPContainer* pictureInPicture() const { return m_pipContainer; }
    const QList<CameraWidget*>& cameras() const { return m_cameras; }
    std::optional<LocalTangentPlane> origin() const { return m_origin; }
    QCustom3DItem* rocket() const { return m_rocket; }
    // Lo nuevo de la trayectoria se carga como mucho 10 veces por segundo; las
    // pruebas lo fuerzan.
    void flushTrajectory() { refreshTrajectory(); }

public slots:
    void resetData();
    // Colores del tema en la vista 3D (Etapa 4).
    void applyTheme(Theme::Mode mode);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    MaximizeMode m_maximizeMode = Grid;

    WindowManager* m_wm = nullptr;
    SensorManager* m_sensorManager = nullptr;
    TopToolbar* m_topToolbar = nullptr;
    CameraWidget* m_camera1 = nullptr;
    CameraWidget* m_camera2 = nullptr;
    CameraWidget* m_camera3 = nullptr;
    CameraWidget* m_camera4 = nullptr;
    QList<CameraWidget*> m_cameras;
    QGridLayout* m_camLayout = nullptr;

    // === Layout principal ===
    QGridLayout* mainLayout = nullptr;
    QWidget* m_centralWidget = nullptr;

    // === Contenedores de visualización ===
    QWidget* containerGeneral2D = nullptr;
    QWidget* container3D = nullptr;
    PiPContainer* m_pipContainer = nullptr;

    // === Gráfico 3D ===
    Q3DScatter* scatterGraph = nullptr;
    QScatter3DSeries* mainSeries = nullptr;
    QScatter3DSeries* trailSeries = nullptr;
    void createSeries();
    // El cohete (modelo CAD) en las dos últimas posiciones.
    QCustom3DItem* m_rocket = nullptr;
    std::unique_ptr<QTemporaryDir> m_meshDir;   // el .obj generado desde el STL
    void createRocket();
    void updateRocket();
    GeoAxisFormatter* m_lonFormatter = nullptr;   // propiedad del eje
    GeoAxisFormatter* m_latFormatter = nullptr;
    void fitCamera();
    float m_fitZoom = 100.0f;
    float m_appliedZoom = 100.0f;
    float m_userZoom = 1.0f;
    // REN-03 (Etapa 5): trayectoria acotada que se añade por partes, en lugar
    // de reconstruir la serie entera con cada muestra.
    TrajectoryBuffer m_trajectory;
    int m_synced = 0;              // puntos de m_trajectory ya cargados en mainSeries
    bool m_reloadAll = false;      // la trayectoria se compactó: recargarla entera
    QTimer* m_refreshTimer = nullptr;
    void refreshTrajectory();
    Timeline m_timeline;   // eje vertical: segundos (DAT-13); antes, número de muestra
    // Origen de las coordenadas locales: la primera posición válida de la sesión.
    std::optional<LocalTangentPlane> m_origin;
    QElapsedTimer m_thumbnailClick;   // último clic en la trayectoria en miniatura
    double m_eastMin = 0.0, m_eastMax = 0.0, m_northMin = 0.0, m_northMax = 0.0;
    double m_altMin = 0.0, m_altMax = 0.0;   // altura (eje vertical, fijado a mano)

    // === Métodos ===
    void applyLayout();

private slots:
    void toggleCameraMaximize(CameraWidget* clickedCamera);

};

#endif // GRAPH3DWINDOW_H
