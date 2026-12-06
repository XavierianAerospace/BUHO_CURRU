#include "core/view/LocalTangentPlane.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kA = 6378137.0;                 // semieje mayor WGS-84 (m)
constexpr double kF = 1.0 / 298.257223563;       // achatamiento WGS-84
constexpr double kE2 = kF * (2.0 - kF);          // excentricidad al cuadrado

double radians(double deg) { return deg * kPi / 180.0; }

void toEcef(double latDeg, double lonDeg, double h, double& x, double& y, double& z)
{
    const double lat = radians(latDeg);
    const double lon = radians(lonDeg);
    const double s = std::sin(lat);
    const double n = kA / std::sqrt(1.0 - kE2 * s * s);   // radio de curvatura en el primer vertical
    x = (n + h) * std::cos(lat) * std::cos(lon);
    y = (n + h) * std::cos(lat) * std::sin(lon);
    z = (n * (1.0 - kE2) + h) * s;
}

} // namespace

LocalTangentPlane::LocalTangentPlane(double latDeg, double lonDeg, double heightM)
    : m_lat0(latDeg), m_lon0(lonDeg)
{
    toEcef(latDeg, lonDeg, heightM, m_x0, m_y0, m_z0);
    m_sinLat = std::sin(radians(latDeg));
    m_cosLat = std::cos(radians(latDeg));
    m_sinLon = std::sin(radians(lonDeg));
    m_cosLon = std::cos(radians(lonDeg));
}

LocalTangentPlane::Enu LocalTangentPlane::toEnu(double latDeg, double lonDeg, double heightM) const
{
    double x, y, z;
    toEcef(latDeg, lonDeg, heightM, x, y, z);
    const double dx = x - m_x0;
    const double dy = y - m_y0;
    const double dz = z - m_z0;
    Enu r;
    r.east = -m_sinLon * dx + m_cosLon * dy;
    r.north = -m_sinLat * m_cosLon * dx - m_sinLat * m_sinLon * dy + m_cosLat * dz;
    r.up = m_cosLat * m_cosLon * dx + m_cosLat * m_sinLon * dy + m_sinLat * dz;
    return r;
}

HorizontalRanges equalScaleRanges(double eastMin, double eastMax, double northMin, double northMax,
                                  double minimumSpan)
{
    const double span = std::max({eastMax - eastMin, northMax - northMin, minimumSpan});
    const double half = span / 2.0;
    const double ce = (eastMin + eastMax) / 2.0;
    const double cn = (northMin + northMax) / 2.0;
    HorizontalRanges r;
    r.eastMin = float(ce - half);
    r.eastMax = float(ce + half);
    r.northMin = float(cn - half);
    r.northMax = float(cn + half);
    return r;
}
