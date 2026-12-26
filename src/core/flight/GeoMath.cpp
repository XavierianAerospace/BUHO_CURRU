#include "core/flight/GeoMath.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double kDeg = 3.14159265358979323846 / 180.0;
}

namespace GeoMath {

double distanceM(const Point& a, const Point& b)
{
    const double dLat = (b.latitude - a.latitude) * kDeg;
    const double dLon = (b.longitude - a.longitude) * kDeg;
    const double s = std::sin(dLat / 2);
    const double t = std::sin(dLon / 2);
    const double h = s * s + std::cos(a.latitude * kDeg) * std::cos(b.latitude * kDeg) * t * t;
    return 2.0 * kEarthRadiusM * std::asin(std::min(1.0, std::sqrt(h)));
}

double bearingDeg(const Point& a, const Point& b)
{
    const double dLon = (b.longitude - a.longitude) * kDeg;
    const double y = std::sin(dLon) * std::cos(b.latitude * kDeg);
    const double x = std::cos(a.latitude * kDeg) * std::sin(b.latitude * kDeg)
                     - std::sin(a.latitude * kDeg) * std::cos(b.latitude * kDeg) * std::cos(dLon);
    const double deg = std::atan2(y, x) / kDeg;
    return deg < 0 ? deg + 360.0 : deg;
}

Point destination(const Point& from, double bearing, double distance)
{
    const double delta = distance / kEarthRadiusM;
    const double theta = bearing * kDeg;
    const double lat1 = from.latitude * kDeg;
    const double lat2 = std::asin(std::sin(lat1) * std::cos(delta)
                                  + std::cos(lat1) * std::sin(delta) * std::cos(theta));
    const double lon2 = from.longitude * kDeg
                        + std::atan2(std::sin(theta) * std::sin(delta) * std::cos(lat1),
                                     std::cos(delta) - std::sin(lat1) * std::sin(lat2));
    double lon = lon2 / kDeg;
    lon = std::fmod(lon + 540.0, 360.0) - 180.0;
    return {lat2 / kDeg, lon};
}

int compassIndex(double bearing)
{
    const double b = std::fmod(std::fmod(bearing, 360.0) + 360.0, 360.0);
    return int(std::floor((b + 22.5) / 45.0)) % 8;
}

} // namespace GeoMath
