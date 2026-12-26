#include "PublicView.h"

#include "FlightMonitor.h"

#include <QGuiApplication>
#include <QIcon>
#include <QKeyEvent>
#include <QLocale>
#include <QPainter>
#include <QScreen>
#include <QTimer>

#include <algorithm>
#include <cmath>

PublicView::PublicView(FlightMonitor* flight, QWidget* parent) : QWidget(parent, Qt::Window), m_flight(flight)
{
    setWindowTitle(tr("XAE_003_Telemetry - Pantalla para el público"));
    setWindowIcon(QIcon(":/assets/logo_xae.png"));
    setAccessibleName(windowTitle());
    m_logo = QPixmap(QStringLiteral(":/assets/logo_xae.png"));
    m_repaint = new QTimer(this);
    m_repaint->setSingleShot(true);
    m_repaint->setInterval(50);
    connect(m_repaint, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    connect(m_flight, &FlightMonitor::updated, this, [this] {
        if (!m_repaint->isActive())
            m_repaint->start();
    });
    resize(1280, 720);
}

void PublicView::showOnBestScreen(const QWidget* reference)
{
    const QScreen* used = reference ? reference->screen() : QGuiApplication::primaryScreen();
    for (QScreen* s : QGuiApplication::screens()) {
        if (s == used)
            continue;
        setGeometry(s->geometry());
        showFullScreen();
        return;
    }
    show();
    raise();
}

void PublicView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.fillRect(rect(), QColor(0x0D, 0x11, 0x17));
    // Todo se mide en centésimas del lado que limita: se ve igual en cualquier pantalla.
    const double u = std::min(width() / 160.0, height() / 90.0);
    const QColor ink(0xE6, 0xED, 0xF3), muted(0x9D, 0xA7, 0xB3), accent(0x56, 0xB4, 0xE9);
    const auto text = [&](QRectF area, int align, const QString& s, double size, const QColor& c, bool bold = false) {
        QFont f(QStringLiteral("Segoe UI"));
        // En puntos, según la densidad de esta pantalla.
        const double points = std::max(1.0, size * u * 72.0 / logicalDpiY());
        f.setPointSizeF(points);
        f.setBold(bold);
        // Un número largo se encoge antes que salirse de su sitio.
        const double wide = QFontMetricsF(f, this).horizontalAdvance(s);
        if (wide > area.width())
            f.setPointSizeF(points * area.width() / wide * 0.98);
        p.setFont(f);
        p.setPen(c);
        p.drawText(area, align, s);
    };
    const FlightState& s = m_flight->state();
    const double m = 6 * u;
    const double w = width() - 2 * m;
    p.drawPixmap(QRectF(m, m, 13 * u, 13 * u), m_logo, m_logo.rect());
    text(QRectF(m + 16 * u, m, w / 2, 13 * u), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("XAE_003"), 7, ink, true);
    text(QRectF(m + w / 2, m, w / 2, 13 * u), Qt::AlignRight | Qt::AlignVCenter, FlightMonitor::missionTime(s.tPlusS), 11, ink, true);

    text(QRectF(m, 22 * u, w, 12 * u), Qt::AlignLeft | Qt::AlignVCenter, FlightMonitor::phaseName(s.phase), 9, accent, true);
    const auto metric = [&](double x, const QString& title, const QString& value) {
        const QRectF box(x, 36 * u, w / 2 - 2 * u, 34 * u);
        text(QRectF(box.left(), box.top(), box.width(), 6 * u), Qt::AlignLeft | Qt::AlignVCenter, title, 4, muted);
        text(QRectF(box.left(), box.top() + 6 * u, box.width(), 26 * u), Qt::AlignLeft | Qt::AlignVCenter, value, 20, ink, true);
    };
    metric(m, tr("Altura"), FlightMonitor::metres(s.height));
    metric(m + w / 2, tr("Velocidad vertical"),
           std::isfinite(s.verticalSpeed) ? tr("%1 m/s").arg(QLocale().toString(std::round(s.verticalSpeed) + 0.0, 'f', 0)) : QStringLiteral("—"));

    // Perfil del vuelo: la barra llena es la altura actual frente a la máxima.
    const QRectF bar(m, 74 * u, w, 2 * u);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x30, 0x36, 0x3D));
    p.drawRoundedRect(bar, u, u);
    const double fraction = s.maxHeight > 0 && std::isfinite(s.height) ? std::clamp(s.height / s.maxHeight, 0.0, 1.0) : 0.0;
    if (fraction > 0) {
        p.setBrush(accent);
        p.drawRoundedRect(QRectF(bar.left(), bar.top(), std::max(2 * u, bar.width() * fraction), bar.height()), u, u);
    }
    text(QRectF(m, 78 * u, w, 7 * u), Qt::AlignLeft | Qt::AlignVCenter, tr("Altura máxima: %1").arg(FlightMonitor::metres(s.maxHeight)), 4.5, muted);
    if (m_flight->signalLost())
        text(QRectF(m, 78 * u, w, 7 * u), Qt::AlignRight | Qt::AlignVCenter, tr("Buscando señal…"), 4.5, QColor(0xE6, 0x9F, 0x00));
}

void PublicView::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape)
        close();
    else if (event->key() == Qt::Key_F11)
        isFullScreen() ? showNormal() : showFullScreen();
    else
        QWidget::keyPressEvent(event);
}

void PublicView::mouseDoubleClickEvent(QMouseEvent*) { close(); }
