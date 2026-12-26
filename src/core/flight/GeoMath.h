#ifndef BUHO_CORE_FLIGHT_GEOMATH_H
#define BUHO_CORE_FLIGHT_GEOMATH_H

// Distancias y rumbos sobre la esfera de radio medio (6 371 km), para guiar la
// recuperación y proyectar el punto de caída. El error frente al elipsoide es
// menor del 0,6 %: a 1 km, unos pocos metros, menos que un GPS sin corrección.
namespace GeoMath {

constexpr double kEarthRadiusM = 6371008.8;

struct Point {
    double latitude = 0.0;    // grados
    double longitude = 0.0;   // grados
};

double distanceM(const Point& a, const Point& b);
// Rumbo inicial de `a` a `b`, en grados desde el norte (0 a 360).
double bearingDeg(const Point& a, const Point& b);
// Punto a `distanceM` metros de `from` con rumbo `bearingDeg`.
Point destination(const Point& from, double bearingDeg, double distanceM);
// Índice 0 a 7 del rumbo en la rosa de 8 vientos (0 = N, 1 = NE, ... 7 = NO).
int compassIndex(double bearingDeg);

} // namespace GeoMath

#endif // BUHO_CORE_FLIGHT_GEOMATH_H
