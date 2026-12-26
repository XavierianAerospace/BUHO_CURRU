#include "ChartPanel.h"

#include <QFontMetricsF>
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
    // UI-08: 120 de alto para que la ventana 2D clásica quepa en 1366×768 al 125 %
    // (antes 150: 906×598 de mínimo). Solo cuenta si la ventana es pequeña; con
    // espacio, las gráficas se reparten igual que antes.
    setMinimumSize(150, 120);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setChart(m_chart);
    // Después de setChart: el fondo se pinta en chart(), que antes era nulo, y la
    // ventana 2D clásica quedaba con el fondo blanco de Qt Charts (UI-09).
    applyTheme(m_mode);

    connect(this, &HoverChartView::hoverUpdate, this,
            [this](QPointF chartPos, QPoint, bool inside) { onHover(chartPos, inside); });
    connect(m_series, &QLineSeries::pointsReplaced, this, [this] { drawOverlay(); });
    // Arrastrar o hacer zoom cambia el intervalo: se carga en el próximo refresco.
    connect(m_axisX, &QValueAxis::rangeChanged, this, [this](qreal, qreal) {
        if (!m_settingRange && !m_buffer.empty()) {
            m_dirty = true;
            if (!m_refreshQueued) {
                m_refreshQueued = true;
                QMetaObject::invokeMethod(this, [this] { m_refreshQueued = false; refresh(); }, Qt::QueuedConnection);
            }
        }
        drawOverlay();
    });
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
    m_axisX->setTitleText(axisTitle(Qt::Horizontal));
    m_axisY->setTitleText(axisTitle(Qt::Vertical));
    for (QValueAxis* axis : {m_axisX, m_axisY})
        axis->setRange(0, 1);
    m_chart->addAxis(m_axisX, Qt::AlignBottom);
    m_chart->addAxis(m_axisY, Qt::AlignLeft);
    m_series->attachAxis(m_axisX);
    m_series->attachAxis(m_axisY);

    m_chart->setTitle("");
    // REN-02: sin animaciones (con datos en streaming solo cuestan CPU).
    m_chart->setAnimationOptions(QChart::NoAnimation);
    m_chart->setMargins(QMargins(0, 0, 0, 0));
    m_chart->layout()->setContentsMargins(0, 0, 0, 0);

    m_badge = new QGraphicsSimpleTextItem(m_chart);
    QFont f = m_badge->font();
    f.setBold(true);
    f.setPointSizeF(Theme::Type::caption);
    m_badge->setFont(f);
    m_badge->setZValue(10);
    m_badge->hide();
    connect(m_chart, &QChart::plotAreaChanged, this, [this](const QRectF& plot) {
        updateBadge();
        // Fuera del cálculo de la disposición, que es quien emite esta señal.
        if (plot.size() != m_fittedPlot && !m_fitQueued) {
            m_fitQueued = true;
            QMetaObject::invokeMethod(this, [this] { m_fitQueued = false; fitAxisTitles(m_chart->plotArea().size()); }, Qt::QueuedConnection);
        }
    });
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
        if (autoFollow() && !m_buffer.empty())
            reframe(m_lastWindowSeconds);
        event->accept();
        return;
    }
    HoverChartView::keyPressEvent(event);
}

QString ChartPanel::axisTitle(Qt::Orientation orientation) const
{
    return orientation == Qt::Horizontal ? tr("Tiempo (s)") : DashboardViewModel::axisTitle(m_spec);
}

// Qt Charts recorta un título que no cabe letra por letra, con un documento de texto
// en cada intento, y lo repite en cada cambio de eje: 47 ms por refresco en vez de 3
// (medido), con diez gráficas. Se le da uno que quepa (el completo, la unidad o
// ninguno), una vez por cambio de tamaño.
void ChartPanel::fitAxisTitles(const QSizeF& plot)
{
    m_fittedPlot = plot;
    constexpr double margin = 12;   // el de QTextDocument, a los dos lados
    const auto fit = [&](QValueAxis* axis, Qt::Orientation orientation, const QString& unit, double room) {
        const QFontMetricsF metrics(axis->titleFont());
        const auto fits = [&](const QString& t) { return !t.isEmpty() && metrics.horizontalAdvance(t) + margin <= room; };
        QString text = axisTitle(orientation);
        if (!fits(text))
            text = unit;
        const bool visible = fits(text);
        if (axis->isTitleVisible() != visible)
            axis->setTitleVisible(visible);
        if (visible && axis->titleText() != text)
            axis->setTitleText(text);
    };
    fit(m_axisX, Qt::Horizontal, QStringLiteral("s"), plot.width());
    fit(m_axisY, Qt::Vertical, m_spec.unit, plot.height());
}

void ChartPanel::resizeEvent(QResizeEvent* event)
{
    // Antes de que Qt Charts se recoloque: lo que cambia la ventana, cambia la gráfica.
    if (event->oldSize().isValid())
        fitAxisTitles(m_chart->plotArea().size() + QSizeF(event->size() - event->oldSize()));
    HoverChartView::resizeEvent(event);
    updateBadge();
}

void ChartPanel::addPoint(const DashboardViewModel::ChartUpdate& update, int windowSeconds)
{
    m_lastWindowSeconds = windowSeconds;
    m_buffer.append(update.t, update.value);
    m_pendingAlert = update.alertLevel;
    m_pendingText = update.text;
    m_dirty = true;
}

void ChartPanel::refresh()
{
    if (!m_dirty)
        return;
    m_dirty = false;
    setAlertLevel(m_pendingAlert);
    updateBadge();
    if (!m_pendingText.isEmpty())
        m_series->setName(m_pendingText);
    if (autoFollow() && !m_buffer.empty()) {   // si el usuario la arrastró, no se mueve sola
        m_settingRange = true;
        const auto x = DashboardViewModel::xRange(m_buffer.last().t, m_lastWindowSeconds);
        m_axisX->setRange(x.first, x.second);
        // Igual que antes punto a punto: el eje Y solo se amplía.
        for (double value : {m_buffer.minValue(), m_buffer.maxValue()}) {
            const auto y = DashboardViewModel::yRangeWith(m_axisY->min(), m_axisY->max(), value);
            if (m_axisY->min() == m_axisY->max()) {
                m_axisY->setRange(y.first, y.second);
            } else {
                if (y.second > m_axisY->max()) m_axisY->setMax(y.second);
                if (y.first < m_axisY->min()) m_axisY->setMin(y.first);
            }
        }
        m_settingRange = false;
    }
    loadVisible();
}

// Al seguir la telemetría solo se dibuja el intervalo visible. La reserva
// lateral se usa al navegar por el historial, para arrastrar sin huecos.
void ChartPanel::loadVisible()
{
    const double t0 = m_axisX->min();
    const double t1 = m_axisX->max();
    const double span = std::max(t1 - t0, 0.0);
    const int columns = std::max(100, int(m_chart->plotArea().width()));
    if (autoFollow()) {
        const double edge = span / columns;   // una columna para cerrar el trazo en cada borde
        const auto points = m_buffer.visible(t0 - edge, t1 + edge, 2 * (columns + 2));
        if (points.size() >= 2 || m_buffer.firstT() >= t0 - edge) {
            m_series->replace(points);
            return;
        }
        // Si solo hay una muestra visible, conserva el tramo que entra desde
        // la ventana anterior. Sin ese punto QLineSeries no dibuja la línea.
    }
    m_series->replace(m_buffer.visible(t0 - span, t1 + span, 6 * columns));
}

void ChartPanel::reframe(int windowSeconds)
{
    if (m_buffer.empty())
        return;
    m_lastWindowSeconds = windowSeconds;
    m_settingRange = true;
    const auto x = DashboardViewModel::xRange(m_buffer.last().t, windowSeconds);
    m_axisX->setRange(x.first, x.second);
    m_settingRange = false;
    loadVisible();
}

void ChartPanel::clear()
{
    m_buffer.clear();
    m_dirty = false;
    m_pendingAlert = 0;
    m_pendingText.clear();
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
// El punto guardado más cercano (no solo los dibujados): en los últimos
// ~22 min a 50 Hz, la muestra exacta; antes, el mínimo o el máximo de su
// segundo, que también son muestras reales.
QPointF ChartPanel::nearestByX(double x) const
{
    const auto p = m_buffer.nearest(x);
    return p ? QPointF(p->t, p->v) : QPointF(x, 0);
}

void ChartPanel::drawOverlay()
{
    if (!m_inside || m_buffer.empty()) {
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
