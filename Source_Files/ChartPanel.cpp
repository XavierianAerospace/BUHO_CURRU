#include "ChartPanel.h"

#include <QGraphicsEllipseItem>
#include <QGraphicsLayout>
#include <QGraphicsLineItem>
#include <QGraphicsScene>
#include <QGraphicsTextItem>

#include <cmath>

ChartPanel::ChartPanel(const ChartSpec& spec, const QColor& color, QWidget* parent)
    : HoverChartView(parent), m_spec(spec)
{
    buildChart(color);

    setRenderHint(QPainter::Antialiasing, true);
    setMinimumSize(150, 150);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setChart(m_chart);

    connect(this, &HoverChartView::hoverUpdate, this,
            [this](QPointF chartPos, QPoint, bool inside) { onHover(chartPos, inside); });
    connect(m_series, &QLineSeries::pointAdded, this, [this](int) { drawOverlay(); });
    connect(m_series, &QLineSeries::pointRemoved, this, [this](int) { drawOverlay(); });
    connect(m_series, &QLineSeries::pointReplaced, this, [this](int) { drawOverlay(); });
    connect(m_axisX, &QValueAxis::rangeChanged, this, [this](qreal, qreal) { drawOverlay(); });
    connect(m_axisY, &QValueAxis::rangeChanged, this, [this](qreal, qreal) { drawOverlay(); });
}

void ChartPanel::buildChart(const QColor& color)
{
    m_chart = new QChart();
    m_series = new QLineSeries();
    m_series->setObjectName(m_spec.name);
    m_series->setProperty("tipoDato", m_spec.unit);
    m_series->setName(DashboardViewModel::emptyText(m_spec));   // sin dato hasta la primera muestra
    m_series->setColor(color);
    m_chart->addSeries(m_series);

    m_axisX = new QValueAxis();
    m_axisY = new QValueAxis();
    m_axisX->setTitleText("Tiempo (s)");
    m_axisY->setTitleText(QString("%1 (%2)").arg(m_spec.yTitle, m_spec.unit));
    for (QValueAxis* axis : {m_axisX, m_axisY}) {
        axis->setLabelsColor(Qt::white);
        axis->setTitleBrush(QBrush(Qt::white));
        axis->setRange(0, 1);
    }
    m_chart->addAxis(m_axisX, Qt::AlignBottom);
    m_chart->addAxis(m_axisY, Qt::AlignLeft);
    m_series->attachAxis(m_axisX);
    m_series->attachAxis(m_axisY);

    m_chart->setTitle("");
    m_chart->setTitleBrush(QBrush(Qt::white));
    m_chart->legend()->setLabelColor(Qt::white);
    m_chart->setBackgroundBrush(QBrush(Qt::black));
    m_chart->setAnimationOptions(QChart::SeriesAnimations);
    m_chart->setMargins(QMargins(0, 0, 0, 0));
    m_chart->layout()->setContentsMargins(0, 0, 0, 0);
}

void ChartPanel::addPoint(const DashboardViewModel::ChartUpdate& update, int windowSeconds)
{
    setAlertLevel(update.alertLevel);
    m_series->append(update.t, update.value);
    m_series->setName(update.text);
    if (!autoFollow())
        return;   // el usuario arrastró la gráfica: no se mueve sola
    const auto x = DashboardViewModel::xRange(update.t, windowSeconds);
    m_axisX->setRange(x.first, x.second);
    const auto y = DashboardViewModel::yRangeWith(m_axisY->min(), m_axisY->max(), update.value);
    if (m_axisY->min() == m_axisY->max()) {
        m_axisY->setRange(y.first, y.second);
    } else {
        if (y.second > m_axisY->max()) m_axisY->setMax(y.second);
        if (y.first < m_axisY->min()) m_axisY->setMin(y.first);
    }
}

void ChartPanel::reframe(int windowSeconds)
{
    if (m_series->count() == 0)
        return;
    const auto x = DashboardViewModel::xRange(m_series->points().constLast().x(), windowSeconds);
    m_axisX->setRange(x.first, x.second);
}

void ChartPanel::clear()
{
    m_series->clear();
    m_axisX->setRange(0.0, 1.0);
    m_axisY->setRange(0.0, 1.0);
    setAutoFollow(true);
}

void ChartPanel::onHover(QPointF chartPos, bool inside)
{
    m_inside = inside;
    if (!inside) {
        clearOverlay();
        return;
    }
    m_lastX = chartPos.x();
    drawOverlay();
}

void ChartPanel::clearOverlay()
{
    if (!scene())
        return;
    if (m_line) { scene()->removeItem(m_line); delete m_line; m_line = nullptr; }
    if (m_dot)  { scene()->removeItem(m_dot);  delete m_dot;  m_dot  = nullptr; }
    if (m_text) { scene()->removeItem(m_text); delete m_text; m_text = nullptr; }
}

// Búsqueda binaria del punto más cercano por X (los puntos están ordenados).
QPointF ChartPanel::nearestByX(double x) const
{
    const auto pts = m_series->points();
    if (pts.isEmpty())
        return QPointF(x, 0);
    int lo = 0, hi = int(pts.size()) - 1, idx = 0;
    while (lo <= hi) {
        const int m = (lo + hi) / 2;
        if (pts[m].x() < x) {
            lo = m + 1;
        } else {
            idx = m;
            hi = m - 1;
        }
    }
    if (idx > 0 && std::abs(pts[idx - 1].x() - x) < std::abs(pts[idx].x() - x))
        --idx;
    return pts[idx];
}

void ChartPanel::drawOverlay()
{
    if (!m_inside || m_series->count() == 0) {
        clearOverlay();
        return;
    }
    const QPointF p = nearestByX(m_lastX);
    const QPointF scenePos = m_chart->mapToPosition(p, m_series);
    if (!m_chart->plotArea().contains(scenePos)) {
        clearOverlay();
        return;
    }
    clearOverlay();
    m_line = scene()->addLine(scenePos.x(), m_chart->plotArea().top(), scenePos.x(), m_chart->plotArea().bottom(),
                              QPen(Qt::white, 1, Qt::DashLine));
    m_dot = scene()->addEllipse(scenePos.x() - 4, scenePos.y() - 4, 8, 8, QPen(m_series->color(), 2),
                                QBrush(m_series->color()));
    m_text = scene()->addText(DashboardViewModel::hoverText(p.x(), p.y(), m_spec.unit));
    m_text->setDefaultTextColor(Qt::white);
    QFont f = m_text->font();
    f.setBold(true);
    f.setPointSize(9);
    m_text->setFont(f);

    // La leyenda muestra el valor bajo el ratón.
    m_series->setName(DashboardViewModel::valueText(m_spec, p.y()));
    placeTooltip(scenePos);
}

// Mantiene el valor dentro del área de la gráfica.
void ChartPanel::placeTooltip(const QPointF& scenePos)
{
    const QRectF pr = m_chart->plotArea();
    const QRectF tr = m_text->boundingRect();
    QPointF tp(scenePos.x() + 12, scenePos.y() - tr.height() - 6);
    if (tp.x() + tr.width() > pr.right())   tp.setX(scenePos.x() - tr.width() - 12);
    if (tp.y() < pr.top())                  tp.setY(scenePos.y() + 12);
    if (tp.y() + tr.height() > pr.bottom()) tp.setY(pr.bottom() - tr.height() - 6);
    m_text->setPos(tp);
}
