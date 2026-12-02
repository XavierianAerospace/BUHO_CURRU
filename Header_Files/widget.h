#ifndef WIDGET_H
#define WIDGET_H

#include "ChartPanel.h"
#include "DashboardViewModel.h"
#include "HoverChartView.h"
#include "SensorManager.h"
#include "Theme.h"
#include "TopToolbar.h"
#include "WindowManager.h"
#include "core/telemetry/SensorData.h"

#include <QLabel>
#include <QSlider>
#include <QElapsedTimer>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QGridLayout;
class QHBoxLayout;

// Ventana de gráficas 2D («Operación»): 10 gráficas, servos, indicadores y
// paquete recibido.
//
// Etapa 2 (COD-01): la lógica de presentación está en DashboardViewModel
// (probada sin interfaz) y cada gráfica es un ChartPanel.
// Etapa 4: colores y tipografía del tema (sin estilos sueltos), solo los servos
// que existen en la trama (1 a 4), indicadores con nombres correctos (UI-05) y,
// dentro de la ventana principal, sin la barra superior propia: sus controles
// están en la cabecera y los menús de la ventana principal.
class Widget : public QWidget {
    Q_OBJECT

public:
    // Etapa 2: recibe el coordinador de la aplicación por constructor (antes
    // usaba el singleton WindowManager::instance()).
    explicit Widget(WindowManager* windows, QWidget* parent = nullptr);
    ~Widget() override;

    // Espacio en una gráfica: pausa o reanuda el seguimiento de todas.
    void toggleFollow();
    const QVector<ChartPanel*>& panels() const { return m_panels; }
    // Aplica ya lo pendiente (gráficas y etiquetas) sin esperar al refresco.
    void refreshNow();
    // Periodo mínimo entre refrescos (REN-02): 25 ms, 40 Hz como mucho, sea
    // cual sea la frecuencia de la trama. Medido a 50 Hz (Test_Results §8):
    // con 50 ms la latencia serie → gráfica era p95 ≈ 116 ms, con 33 ms
    // 88–99 ms y con 25 ms 77–82 ms (objetivo < 100 ms).
    static constexpr int kRefreshMs = 25;

public slots:
    void resetCharts();

private:
    void buildCharts(QGridLayout* grid);
    void buildServos(QGridLayout* grid);
    void buildStatusPanel(QGridLayout* grid);
    void buildTimeWindow(QHBoxLayout* row);
    void buildIndicators(QHBoxLayout* row);
    void connectSerialIndicators();
    void connectSession();
    void onSample(const SensorData& sample);
    void onWindowChanged(int sliderPosition);
    void onFileMode(bool enabled, const QString& fileName);
    void applyTheme(Theme::Mode mode);

    WindowManager* m_wm = nullptr;
    SensorManager* m_sensorManager = nullptr;
    TopToolbar* m_topToolbar = nullptr;
    DashboardViewModel m_model;

    QVector<ChartPanel*> m_panels;   // en el orden de DashboardViewModel::charts()

    QLabel* labelServos[4] = {};
    // Indicadores
    QLabel* m_rateLabel = nullptr;       // Frecuencia: tramas en el último segundo (UI-01)
    QLabel* m_startLabel = nullptr;      // Inicio de la sesión
    QLabel* m_gpsDateLabel = nullptr;    // Fecha GPS (antes «Satélital», UI-05)
    QLabel* m_localDateLabel = nullptr;
    QLabel* m_localTimeLabel = nullptr;
    QLabel* labelCom = nullptr;
    QLabel* labelBaud = nullptr;
    QLabel* labelRaw = nullptr;

    // Ventana de tiempo
    QSlider* winSlider = nullptr;
    QLabel* winText = nullptr;
    int windowSec = 0;

    QTimer* m_rateTimer = nullptr;
    QTimer* m_refreshTimer = nullptr;   // refresco agrupado (REN-02)
    QElapsedTimer m_lastRefresh;
    DashboardViewModel::SampleUpdate m_pendingLabels;
    bool m_labelsPending = false;
    int m_tramasEnSegundo = 0;
    bool modoArchivo_ = false;
};

#endif // WIDGET_H
