#ifndef WIDGET_H
#define WIDGET_H

#include "ChartPanel.h"
#include "DashboardViewModel.h"
#include "HoverChartView.h"
#include "SensorManager.h"
#include "TopToolbar.h"
#include "WindowManager.h"
#include "core/telemetry/SensorData.h"

#include <QLabel>
#include <QSlider>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QGridLayout;
class QHBoxLayout;

// Ventana de gráficas 2D: 10 gráficas, servos, indicadores y paquete recibido.
//
// Etapa 2 (COD-01): el constructor tenía 543 líneas. Ahora la lógica de
// presentación está en DashboardViewModel (probada sin interfaz), cada gráfica
// es un ChartPanel y esta clase solo monta el panel y conecta las señales. El
// aspecto y el comportamiento no cambian (tst_dashboard_snapshot).
class Widget : public QWidget {
    Q_OBJECT

public:
    // Etapa 2: recibe el coordinador de la aplicación por constructor (antes
    // usaba el singleton WindowManager::instance()).
    explicit Widget(WindowManager* windows, QWidget* parent = nullptr);
    ~Widget() override;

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

    WindowManager* m_wm = nullptr;
    SensorManager* m_sensorManager = nullptr;
    TopToolbar* m_topToolbar = nullptr;
    DashboardViewModel m_model;

    QVector<ChartPanel*> m_panels;   // en el orden de DashboardViewModel::charts()

    QLabel* labelServos[6] = {};
    // Indicadores: Conexión, T. Inicio, Paracaídas, Satélital, F. Local, H. Local,
    // Puerto, Velocidad.
    QLabel* labelStatus[8] = {};
    QLabel* labelCom = nullptr;
    QLabel* labelBaud = nullptr;
    QLabel* labelRaw = nullptr;

    // Ventana de tiempo
    QSlider* winSlider = nullptr;
    QLabel* winText = nullptr;
    int windowSec = 0;

    QTimer* m_rateTimer = nullptr;   // indicador "Conexión": tramas por segundo (UI-01)
    int m_tramasEnSegundo = 0;
    bool modoArchivo_ = false;
};

#endif // WIDGET_H
