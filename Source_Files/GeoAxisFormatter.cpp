#include "GeoAxisFormatter.h"

#include <QtDataVisualization/QValue3DAxis>

#include <algorithm>
#include <cmath>

GeoAxisFormatter::GeoAxisFormatter(Kind kind, QObject* parent) : QValue3DAxisFormatter(parent), m_kind(kind) {}

void GeoAxisFormatter::setOrigin(const std::optional<LocalTangentPlane>& origin)
{
    m_origin = origin;
    markDirty(true);
}

int GeoAxisFormatter::decimalsFor(double axisSpanMetres)
{
    const double degrees = std::max(axisSpanMetres, 1e-3) / 111000.0;   // ~1° de arco en metros
    return std::clamp(int(std::ceil(-std::log10(degrees / 5.0))) + 1, 1, 7);
}

QString GeoAxisFormatter::labelFor(double metres, double axisSpanMetres) const
{
    if (!m_origin)
        return QStringLiteral("—");
    const LocalTangentPlane::Geodetic g =
        m_kind == Kind::Longitude ? m_origin->toGeodetic(metres, 0.0) : m_origin->toGeodetic(0.0, metres);
    const double deg = m_kind == Kind::Longitude ? g.longitude : g.latitude;
    return QString::number(deg, 'f', decimalsFor(axisSpanMetres)) + QStringLiteral("°");
}

QValue3DAxisFormatter* GeoAxisFormatter::createNewInstance() const
{
    return new GeoAxisFormatter(m_kind);
}

void GeoAxisFormatter::populateCopy(QValue3DAxisFormatter& copy) const
{
    QValue3DAxisFormatter::populateCopy(copy);
    auto& c = static_cast<GeoAxisFormatter&>(copy);
    c.m_kind = m_kind;
    c.m_origin = m_origin;
}

QString GeoAxisFormatter::stringForValue(qreal value, const QString& format) const
{
    Q_UNUSED(format)
    const double span = axis() ? double(axis()->max() - axis()->min()) : 0.0;
    return labelFor(value, span);
}
