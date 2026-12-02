#include "ChartPanel.h"

#include <QGraphicsEllipseItem>
#include <QGraphicsSimpleTextItem>
#include <QKeyEvent>
#include <QGraphicsLayout>
#include <QGraphicsLineItem>
#include <QGraphicsScene>
#include <QGraphicsTextItem>

#include <cmath>

namespace {

Theme::Family themeFamily(ChartFamily f)
{
    switch (f) {
    case ChartFamily::Attitude: return Theme::Family::Attitude;
    case ChartFamily::Gnss: return Theme::Family::Gnss;
    case ChartFamily::Environment: return Theme::Family::Environment;
    case ChartFamily::Actuators: break;
    }
    return Theme::Family::Actuators;
}

Theme::Level levelOf(int alertLevel)
{
    return alertLevel == 2 ? Theme::Level::Crit : alertLevel == 1 ? Theme::Level::Warn : Theme::Level::Ok;
}

} // namespace

ChartPanel::ChartPanel(const ChartSpec& spec, Theme::Mode mode, QWidget* parent)
    : HoverChartView(parent), m_spec(spec), m_mode(mode)
{
    buildChart();
    setFocusPolicy(Qt::ClickFocus);
    setAccessibleName(spec.name);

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

void ChartPanel::buildChart()
{
    m_chart = new QChart();
    m_series = new QLineSeries();
    m_series->setObjectName(m_spec.name);
    m_series->setProperty("tipoDato", m_spec.unit);
    m_series->setName(DashboardViewModel::emptyText(m_spec));   // sin dato hasta la primera muestra
    m_chart->addSeries(m_series);

    m_axisX = new QValueAxis();
    m_axisY = new QValueAxis();
    m_axisX->setTitleText("Tiempo (s)");
    m_axisY->setTitleText(DashboardViewModel::axisTitle(m_spec));
    for (QValueAxis* axis : {m_axisX, m_axisY})
        axis->setRange(0, 1);
    m_chart->addAxis(m_axisX, Qt::AlignBottom);
    m_chart->addAxis(m_axisY, Qt::AlignLeft);
    m_series->attachAxis(m_axisX);
    m_series->attachAxis(m_axisY);

    m_chart->setTitle("");
    m_chart->setAnimationOptions(QChart::SeriesAnimations);
    m_chart->setMargins(QMargins(0, 0, 0, 0));
    m_chart->layout()->setContentsMargins(0, 0, 0, 0);

    m_badge = new QGraphicsSimpleTextItem(m_chart);
    QFont f = m_badge->font();
    f.setBold(true);
    f.setPointSizeF(Theme::Type::caption);
    m_badge->setFont(f);
    m_badge->setZValue(10);
    m_badge->hide();
    connect(m_chart, &QChart::plotAreaChanged, this, [this](const QRectF&) { updateBadge(); });
    applyTheme(m_mode);
}

void ChartPanel::applyTheme(Theme::Mode mode)
{
    m_mode = mode;
    const Theme::Palette& p = Theme::palette(mode);
    m_series->setColor(Theme::familyColor(mode, themeFamily(m_spec.family)));
    for (QValueAxis* axis : {m_axisX, m_axisY}) {
        axis->setLabelsColor(p.textMuted);
        axis->setTitleBrush(QBrush(p.text));
        axis->setGridLineColor(p.border);
        axis->setLinePenColor(p.border);
    }
    m_chart->setTitleBrush(QBrush(p.text));
    m_chart->legend()->setLabelColor(p.text);
    setAlertColors(p.surface, p.warnTint, p.critTint);
    updateBadge();
}

QString ChartPanel::alertBadgeText() const
{
    if (alertLevel() == 0)
        return QString();
    const Theme::Level level = levelOf(alertLevel());
    return Theme::levelGlyph(level) + QStringLiteral(" ") + Theme::levelName(level);
}

void ChartPanel::updateBadge()
{
    const QString text = alertBadgeText();
    m_badge->setVisible(!text.isEmpty());
    if (text.isEmpty())
        return;
    m_badge->setText(text);
    m_badge->setBrush(Theme::levelColor(m_mode, levelOf(alertLevel())));
    const QRectF area = m_chart->plotArea();
    m_badge->setPos(area.right() - m_badge->boundingRect().width() - 4, area.top() + 2);
}

void ChartPanel::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space) {   // pausa / sigue los datos
        setAutoFollow(!autoFollow());
        if (autoFollow() && m_series->count() > 0)
            reframe(m_lastWindowSeconds);
        event->accept();
        return;
    }
    HoverChartView::keyPressEvent(event);
}

void ChartPanel::resizeEvent(QResizeEvent* event)
{
    HoverChartView::resizeEvent(event);
    updateBadge();
}

void ChartPanel::addPoint(const DashboardViewModel::ChartUpdate& update, int windowSeconds)
{
    m_lastWindowSeconds = windowSeconds;
    setAlertLevel(update.alertLevel);
    updateBadge();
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
    setAlertLevel(0);
    updateBadge();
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
                              QPen(Theme::palette(m_mode).textMuted, 1, Qt::DashLine));
    m_dot = scene()->addEllipse(scenePos.x() - 4, scenePos.y() - 4, 8, 8, QPen(m_series->color(), 2),
                                QBrush(m_series->color()));
    const Theme::Palette& pal = Theme::palette(m_mode);
    m_text = scene()->addText(DashboardViewModel::hoverText(m_spec, p.x(), p.y()));
    m_text->setDefaultTextColor(pal.text);
    QFont f = m_text->font();
    f.setBold(true);
    f.setPointSizeF(Theme::Type::caption);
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
