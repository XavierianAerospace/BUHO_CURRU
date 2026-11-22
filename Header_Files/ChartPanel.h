#ifndef CHARTPANEL_H
#define CHARTPANEL_H

#include "DashboardViewModel.h"
#include "HoverChartView.h"

#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

class QGraphicsEllipseItem;
class QGraphicsLineItem;
class QGraphicsTextItem;

// Una gráfica de la ventana 2D (Etapa 2, COD-01): serie, ejes, leyenda con el
// valor y el overlay del ratón (línea, punto y valor del punto más cercano).
// Antes era un lambda de unas 160 líneas dentro del constructor de Widget,
// repetido para las 10 gráficas. Mismo aspecto y comportamiento.
class ChartPanel : public HoverChartView {
    Q_OBJECT

public:
    ChartPanel(const ChartSpec& spec, const QColor& color, QWidget* parent = nullptr);

    // Una muestra válida: alerta, punto, leyenda y, si sigue los datos, ejes.
    void addPoint(const DashboardViewModel::ChartUpdate& update, int windowSeconds);
    // Reencuadra el eje X a la ventana de tiempo sin borrar datos (deslizador).
    void reframe(int windowSeconds);
    // "Reiniciar": sin puntos, ejes [0, 1] y seguimiento automático.
    void clear();

    QLineSeries* series() const { return m_series; }
    const ChartSpec& spec() const { return m_spec; }

private:
    void buildChart(const QColor& color);
    void onHover(QPointF chartPos, bool inside);
    void drawOverlay();
    void clearOverlay();
    QPointF nearestByX(double x) const;
    void placeTooltip(const QPointF& scene);

    ChartSpec m_spec;
    QChart* m_chart = nullptr;
    QLineSeries* m_series = nullptr;
    QValueAxis* m_axisX = nullptr;
    QValueAxis* m_axisY = nullptr;

    // Overlay del ratón
    QGraphicsLineItem* m_line = nullptr;
    QGraphicsEllipseItem* m_dot = nullptr;
    QGraphicsTextItem* m_text = nullptr;
    bool m_inside = false;
    double m_lastX = 0.0;
};

#endif // CHARTPANEL_H
