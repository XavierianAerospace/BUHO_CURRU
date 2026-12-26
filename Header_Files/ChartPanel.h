#ifndef CHARTPANEL_H
#define CHARTPANEL_H

#include "DashboardViewModel.h"
#include "HoverChartView.h"
#include "Theme.h"
#include "core/view/SeriesBuffer.h"

#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

class QGraphicsEllipseItem;
class QGraphicsLineItem;
class QGraphicsSimpleTextItem;
class QGraphicsTextItem;

// Una gráfica de la ventana 2D (Etapa 2, COD-01): serie, ejes, leyenda con el
// valor y el overlay del ratón (línea, punto y valor del punto más cercano).
// Antes era un lambda de unas 160 líneas dentro del constructor de Widget,
// repetido para las 10 gráficas.
//
// Etapa 4: colores del tema (claro u oscuro) y de la familia de la variable;
// el nivel de alerta se muestra con icono y texto («▲ Aviso», «✖ Crítico»)
// además del fondo, sin parpadeo (UI-06). Espacio pausa o reanuda el
// seguimiento automático (como arrastrar o hacer doble clic).
//
// Etapa 5 (REN-02): los puntos se guardan en un SeriesBuffer (memoria acotada)
// y la serie dibujada es solo el intervalo visible reducido al ancho de la
// gráfica (mínimo y máximo por columna de píxeles). addPoint() solo guarda;
// refresh() —que la ventana llama a 40 Hz como mucho— actualiza serie, ejes y
// leyenda de una vez. Sin animaciones.
class ChartPanel : public HoverChartView {
    Q_OBJECT

public:
    ChartPanel(const ChartSpec& spec, Theme::Mode mode, QWidget* parent = nullptr);

    // Colores del tema y de la familia de la variable.
    void applyTheme(Theme::Mode mode);
    // Texto del indicador de alerta ("" si no hay alerta).
    QString alertBadgeText() const;

    // Una muestra válida: se guarda; se verá en el próximo refresh().
    void addPoint(const DashboardViewModel::ChartUpdate& update, int windowSeconds);
    // Aplica lo pendiente: alerta, leyenda, ejes (si sigue los datos) y la
    // serie del intervalo visible. Sin cambios pendientes no hace nada.
    void refresh();
    bool needsRefresh() const { return m_dirty; }
    // Muestras recibidas desde el último clear() y lo que se guarda de ellas.
    const SeriesBuffer& buffer() const { return m_buffer; }
    // Reencuadra el eje X a la ventana de tiempo sin borrar datos (deslizador).
    void reframe(int windowSeconds);
    // "Reiniciar": sin puntos, ejes [0, 1] y seguimiento automático.
    void clear();

    QLineSeries* series() const { return m_series; }
    const ChartSpec& spec() const { return m_spec; }
    // Título completo de un eje, aunque en pantalla se vea solo la unidad o nada.
    QString axisTitle(Qt::Orientation orientation) const;

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void buildChart();
    void updateBadge();
    void fitAxisTitles(const QSizeF& plot);
    void onHover(QPointF chartPos, bool inside);
    void drawOverlay();
    void clearOverlay();
    QPointF nearestByX(double x) const;
    void loadVisible();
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
    QGraphicsSimpleTextItem* m_badge = nullptr;
    Theme::Mode m_mode = Theme::Mode::Dark;
    bool m_inside = false;
    int m_lastWindowSeconds = 0;
    SeriesBuffer m_buffer;
    bool m_dirty = false;
    QSizeF m_fittedPlot;           // área para la que se ajustaron los títulos
    bool m_fitQueued = false;
    bool m_settingRange = false;   // el cambio de ejes lo hace refresh(), no el usuario
    bool m_refreshQueued = false;  // arrastre o zoom: un refresco encolado basta
    int m_pendingAlert = 0;
    QString m_pendingText;
    double m_lastX = 0.0;
};

#endif // CHARTPANEL_H
