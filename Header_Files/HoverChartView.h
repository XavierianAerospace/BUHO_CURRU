#ifndef HOVERCHARTVIEW_H
#define HOVERCHARTVIEW_H

#include <QBrush>
#include <QColor>
#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <QGraphicsSimpleTextItem>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>

// Vista de gráfica con seguimiento automático, arrastre, aviso por color y
// señal de hover. Etapa 2 (COD-01): sale de widget.h sin cambios para que la
// use ChartPanel.
class HoverChartView : public QChartView {
    Q_OBJECT
public:
    explicit HoverChartView(QWidget* parent=nullptr)
        : QChartView(parent),
          hover_line_(nullptr), hover_point_(nullptr), hover_text_(nullptr),
          m_isPanning(false), m_autoFollow(true), m_alertLevel(0)
    {
        setMouseTracking(true);
        setRenderHint(QPainter::Antialiasing, true);
    }

    void clearHoverElements() {
        if (!scene()) return;
        if (hover_line_)  { scene()->removeItem(hover_line_);  delete hover_line_;  hover_line_  = nullptr; }
        if (hover_point_) { scene()->removeItem(hover_point_); delete hover_point_; hover_point_ = nullptr; }
        if (hover_text_)  { scene()->removeItem(hover_text_);  delete hover_text_;  hover_text_  = nullptr; }
    }

    // Etapa 4 (UI-06): el fondo se tiñe de forma fija según el nivel (antes el
    // crítico parpadeaba a 2 Hz). Quien usa la vista muestra además el icono y el
    // texto del nivel: el color nunca va solo.
    void setAlertColors(const QColor& normal, const QColor& warn, const QColor& crit) {
        m_normalColor = normal;
        m_warnColor = warn;
        m_critColor = crit;
        updateVisuals(colorFor(m_alertLevel));
    }

    void setAlertLevel(int level) {
        if (m_alertLevel == level) return;
        m_alertLevel = level;
        updateVisuals(colorFor(level));
    }

    bool isPanning() const { return m_isPanning; }
    int alertLevel() const { return m_alertLevel; }   // 0 normal, 1 aviso, 2 crítico
    bool autoFollow() const { return m_autoFollow; }
    void setAutoFollow(bool f) { m_autoFollow = f; }

private:
    QColor colorFor(int level) const {
        return level == 2 ? m_critColor : level == 1 ? m_warnColor : m_normalColor;
    }

    void updateVisuals(const QColor& color) {
        setBackgroundBrush(QBrush(color));
        if (chart()) chart()->setBackgroundBrush(QBrush(color));
    }

signals:
    void hoverUpdate(QPointF chartPos, QPoint scenePos, bool insidePlot);

protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton) {
            m_isPanning = true;
            m_autoFollow = false;
            m_lastMousePos = e->pos();
            setCursor(Qt::ClosedHandCursor);
        }
        QChartView::mousePressEvent(e);
    }

    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton) {
            m_isPanning = false;
            setCursor(Qt::ArrowCursor);
        }
        QChartView::mouseReleaseEvent(e);
    }

    void mouseDoubleClickEvent(QMouseEvent* e) override {
        m_autoFollow = true;
        QChartView::mouseDoubleClickEvent(e);
    }

    void mouseMoveEvent(QMouseEvent* e) override {
        if (!chart()) { QChartView::mouseMoveEvent(e); return; }

        if (m_isPanning) {
            QPoint delta = e->pos() - m_lastMousePos;
            chart()->scroll(-delta.x(), -delta.y());
            m_lastMousePos = e->pos();
        }

        const QRectF pa = chart()->plotArea();
        const QPoint p  = e->pos();
        emit hoverUpdate(chart()->mapToValue(p), p, pa.contains(p));
        QChartView::mouseMoveEvent(e);
    }
    void leaveEvent(QEvent* e) override {
        emit hoverUpdate(QPointF(), QPoint(), false);
        QChartView::leaveEvent(e);
    }

public:
    // Punteros a los elementos dibujados (línea/punto/tooltip) para
    QGraphicsLineItem*       hover_line_;
    QGraphicsEllipseItem*    hover_point_;
    QGraphicsSimpleTextItem* hover_text_;

private:
    bool m_isPanning;
    bool m_autoFollow;
    QPoint m_lastMousePos;
    int m_alertLevel;
    QColor m_normalColor = Qt::black;
    QColor m_warnColor = QColor(100, 100, 0);
    QColor m_critColor = QColor(120, 0, 0);
};

#endif // HOVERCHARTVIEW_H
