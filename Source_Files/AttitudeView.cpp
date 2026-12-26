#include "AttitudeView.h"

#include "WindowManager.h"
#include "core/bus/TelemetryBus.h"

#include <QCoreApplication>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>

#include <cmath>

namespace {

QString angleText(double v)
{
    return std::isfinite(v) ? QStringLiteral("%1°").arg(v, 0, 'f', 1) : QStringLiteral("—");
}

} // namespace

AttitudeIndicator::AttitudeIndicator(QWidget* parent) : QWidget(parent)
{
    setAccessibleName(QCoreApplication::translate("AttitudeView", "Horizonte artificial"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void AttitudeIndicator::setAttitude(double rollDeg, double pitchDeg)
{
    m_roll = rollDeg;
    m_pitch = pitchDeg;
    update();
}

void AttitudeIndicator::setTheme(Theme::Mode mode)
{
    m_mode = mode;
    update();
}

QTransform AttitudeIndicator::horizonTransform(double rollDeg, double pitchDeg, const QPointF& center, double pxPerDeg)
{
    QTransform t;
    t.translate(center.x(), center.y());
    t.rotate(-rollDeg);                  // QPainter gira en sentido horario: el horizonte gira al revés que el avión
    t.translate(0, pitchDeg * pxPerDeg); // morro arriba: el horizonte baja
    return t;
}

void AttitudeIndicator::paintEvent(QPaintEvent*)
{
    const Theme::Palette& pal = Theme::palette(m_mode);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const double side = std::min(width(), height()) - 8.0;
    const QRectF dial((width() - side) / 2.0, (height() - side) / 2.0, side, side);
    const QPointF center = dial.center();
    const double pxPerDeg = side / 90.0;   // ±45° de cabeceo visibles
    const bool valid = std::isfinite(m_roll) && std::isfinite(m_pitch);

    QPainterPath clip;
    clip.addEllipse(dial);
    p.setClipPath(clip);
    if (!valid) {
        p.fillRect(dial, pal.surface2);
        p.setClipping(false);
        p.setPen(pal.textMuted);
        p.drawText(dial, Qt::AlignCenter, QCoreApplication::translate("AttitudeView", "Sin dato de actitud"));
        p.setPen(QPen(pal.border, 2));
        p.drawEllipse(dial);
        return;
    }

    // Cielo y tierra en el marco del horizonte.
    p.save();
    p.setTransform(horizonTransform(m_roll, m_pitch, center, pxPerDeg));
    const double big = side * 2;
    p.fillRect(QRectF(-big, -big, 2 * big, big), QColor("#2F6FA8"));   // cielo
    p.fillRect(QRectF(-big, 0, 2 * big, big), QColor("#6B4E2E"));      // tierra
    p.setPen(QPen(Qt::white, 2));
    p.drawLine(QPointF(-big, 0), QPointF(big, 0));
    // Escala de cabeceo cada 10°.
    QFont f = font();
    f.setPointSizeF(Theme::Type::caption);
    p.setFont(f);
    for (int deg = -40; deg <= 40; deg += 10) {
        if (deg == 0)
            continue;
        const double y = -deg * pxPerDeg;
        const double half = (deg % 20 == 0) ? side * 0.12 : side * 0.07;
        p.drawLine(QPointF(-half, y), QPointF(half, y));
        if (deg % 20 == 0)
            p.drawText(QPointF(half + 4, y + 4), QString::number(deg));
    }
    p.restore();

    // Arco de alabeo y marca de alabeo actual.
    p.setClipping(false);
    p.setPen(QPen(pal.text, 2));
    for (int deg : {-60, -45, -30, -20, -10, 0, 10, 20, 30, 45, 60}) {
        p.save();
        p.translate(center);
        p.rotate(deg);
        const double r = side / 2.0;
        p.drawLine(QPointF(0, -r), QPointF(0, -r + ((deg % 30 == 0) ? 14 : 8)));
        p.restore();
    }
    p.save();
    p.translate(center);
    p.rotate(-m_roll);
    QPolygonF pointer;
    pointer << QPointF(0, -side / 2.0 + 16) << QPointF(-7, -side / 2.0 + 28) << QPointF(7, -side / 2.0 + 28);
    p.setBrush(pal.warn);
    p.setPen(Qt::NoPen);
    p.drawPolygon(pointer);
    p.restore();

    // Símbolo del avión (fijo).
    p.setPen(QPen(pal.warn, 4, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(center + QPointF(-side * 0.22, 0), center + QPointF(-side * 0.06, 0));
    p.drawLine(center + QPointF(side * 0.06, 0), center + QPointF(side * 0.22, 0));
    p.drawPoint(center);
    p.setPen(QPen(pal.border, 2));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(dial);
}

AttitudeView::AttitudeView(WindowManager* windows, QWidget* parent) : QWidget(parent), m_wm(windows)
{
    auto* lay = new QGridLayout(this);
    lay->setContentsMargins(12, 12, 12, 12);
    m_indicator = new AttitudeIndicator(this);
    m_indicator->setTheme(m_wm->themeMode());
    lay->addWidget(m_indicator, 0, 0, 4, 1);
    const auto value = [this, lay](int row, const QString& title, QLabel** label) {
        auto* t = new QLabel(title, this);
        t->setProperty("role", "muted");
        *label = new QLabel(QStringLiteral("—"), this);
        (*label)->setProperty("role", "value");
        (*label)->setAccessibleName(title);
        lay->addWidget(t, row, 1);
        lay->addWidget(*label, row, 2);
    };
    value(0, "Roll (alabeo)", &m_roll);
    value(1, "Pitch (cabeceo)", &m_pitch);
    value(2, "Yaw (rumbo)", &m_yaw);
    auto* note = new QLabel(QCoreApplication::translate("AttitudeView", "Convención de ejes por confirmar con el equipo de aviónica [PENDIENTE]. "
                            "El modelo 3D sigue en el visor de mapa 3D y ángulo de ataque (módulo Visores)."), this);
    note->setWordWrap(true);
    note->setProperty("role", "muted");
    lay->addWidget(note, 3, 1, 1, 2);
    lay->setColumnStretch(0, 3);
    lay->setColumnStretch(2, 1);

    if (SensorManager* manager = m_wm->sensorManager())
        connect(manager->bus(), &TelemetryBus::samplePublished, this, &AttitudeView::onSample, Qt::QueuedConnection);
    connect(m_wm, &WindowManager::themeChanged, m_indicator, &AttitudeIndicator::setTheme);
    connect(m_wm, &WindowManager::dataResetRequested, this, [this] {
        m_indicator->setAttitude(SensorData::kNaN, SensorData::kNaN);
        for (QLabel* l : {m_roll, m_pitch, m_yaw})
            l->setText(QStringLiteral("—"));
    });
}

void AttitudeView::onSample(const SensorData& sample)
{
    if (sample.replayed != m_wm->modoArchivo())
        return;   // solo la línea de tiempo actual
    const double roll = sample.numeric(SensorField::Roll);
    const double pitch = sample.numeric(SensorField::Pitch);
    const double yaw = sample.numeric(SensorField::Yaw);
    m_indicator->setAttitude(roll, pitch);
    m_roll->setText(angleText(roll));
    m_pitch->setText(angleText(pitch));
    m_yaw->setText(angleText(yaw));
}

QString AttitudeView::valuesText() const
{
    return tr("roll %1 | pitch %2 | yaw %3").arg(m_roll->text(), m_pitch->text(), m_yaw->text());
}
