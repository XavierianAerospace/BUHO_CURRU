#include "core/quality/DataCleaner.h"

#include <cmath>
#include <numeric>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;

// Campos con detección estadística (los mismos que antes de la Etapa 1).
constexpr SensorField kLinearFields[] = {SensorField::Latitude, SensorField::Longitude,
                                         SensorField::AltDiff, SensorField::Pressure,
                                         SensorField::Temperature};
constexpr SensorField kAngleFields[] = {SensorField::Roll, SensorField::Pitch, SensorField::Yaw};

double wrap180(double deg)
{
    double x = std::fmod(deg + 180.0, 360.0);
    if (x < 0)
        x += 360.0;
    return x - 180.0;
}

bool outside(double v, double lo, double hi) { return v < lo || v > hi; }

// |x - media| > 3σ (lineal). σ ≈ 0 desactiva la prueba, como antes.
bool linearOutlier(const std::deque<double>& h, double x)
{
    const double n = double(h.size());
    const double mean = std::accumulate(h.begin(), h.end(), 0.0) / n;
    double sq = 0;
    for (double v : h)
        sq += (v - mean) * (v - mean);
    const double sigma = std::sqrt(sq / n);
    return sigma > 1e-4 && std::fabs(x - mean) > 3.0 * sigma;
}

// Igual, con media circular y diferencias envueltas a (-180, 180]: el cruce
// 359° -> 1° es una diferencia de 2°, no de 358° (DAT-06).
bool circularOutlier(const std::deque<double>& h, double x)
{
    double s = 0, c = 0;
    for (double v : h) {
        s += std::sin(v * kDeg);
        c += std::cos(v * kDeg);
    }
    const double mean = std::atan2(s, c) / kDeg;
    double sq = 0;
    for (double v : h) {
        const double d = wrap180(v - mean);
        sq += d * d;
    }
    const double sigma = std::sqrt(sq / double(h.size()));
    return sigma > 1e-4 && std::fabs(wrap180(x - mean)) > 3.0 * sigma;
}

} // namespace

std::string DataCleaner::assess(SensorData& d)
{
    d.invalidMask = invalidFields(d);
    d.suspectMask = suspectFields(d);
    updateHistory(d);
    return errorDetail(d);
}

void DataCleaner::reset()
{
    history_.clear();
}

// Plausibilidad física. Mismos límites que la antigua corrección, salvo:
//   - 0 satélites es una medición real (sin fix), no un error; un valor negativo
//     es "sin dato";
//   - un servo en 0° es una orden válida (DAT-05);
//   - HDOP > 20 es posible (geometría pobre): se registra como error, no se invalida.
// Los valores ausentes (NaN) no se evalúan.
uint32_t DataCleaner::invalidFields(const SensorData& d)
{
    uint32_t m = 0;
    const auto mark = [&](bool bad, SensorField f) {
        if (bad)
            m |= fieldBit(f);
    };
    mark(outside(d.latitude, -90, 90), SensorField::Latitude);
    mark(outside(d.longitude, -180, 180), SensorField::Longitude);
    mark(d.satellites > 100, SensorField::Satellites);
    mark(d.hdop <= 0, SensorField::Hdop);
    mark(std::fabs(d.Roll) > 360, SensorField::Roll);
    mark(std::fabs(d.Pitch) > 360, SensorField::Pitch);
    mark(std::fabs(d.Yaw) > 360, SensorField::Yaw);
    mark(std::fabs(d.AltDiff) > 50000, SensorField::AltDiff);
    mark(outside(d.Servo1, 0, 180), SensorField::Servo1);
    mark(outside(d.Servo2, 0, 180), SensorField::Servo2);
    mark(outside(d.Servo3, 0, 180), SensorField::Servo3);
    mark(outside(d.Servo4, 0, 180), SensorField::Servo4);
    mark(d.pressure <= 0 || d.pressure > 2000, SensorField::Pressure);
    mark(outside(d.temperature, -50, 85), SensorField::Temperature);
    return m;
}

// Reglas del registro errores_sensores.csv: idénticas a las anteriores a la Etapa 1.
std::string DataCleaner::errorDetail(const SensorData& d)
{
    std::string detail;
    if (outside(d.latitude, -90, 90)) detail += "Latitud ";
    if (outside(d.longitude, -180, 180)) detail += "Longitud ";
    if (d.satellites <= 0) detail += "Satélites ";
    if (d.hdop <= 0 || d.hdop > 20) detail += "HDOP ";
    return detail;
}

uint32_t DataCleaner::suspectFields(const SensorData& d) const
{
    uint32_t m = 0;
    const auto check = [&](SensorField f, bool circular) {
        const double x = d.numeric(f);
        if (!std::isfinite(x))
            return;
        const auto it = history_.find(f);
        if (it == history_.end() || it->second.size() < kMinHistory)
            return;
        if (circular ? circularOutlier(it->second, x) : linearOutlier(it->second, x))
            m |= fieldBit(f);
    };
    for (SensorField f : kLinearFields)
        check(f, false);
    for (SensorField f : kAngleFields)
        check(f, true);
    return m;
}

// El historial guarda los valores CRUDOS válidos (incluidos los sospechosos):
// nunca un valor imputado, así que una tendencia real no se congela (DAT-01).
void DataCleaner::updateHistory(const SensorData& d)
{
    const auto add = [&](SensorField f) {
        const double x = d.numeric(f);
        if (!std::isfinite(x))
            return;
        auto& h = history_[f];
        h.push_back(x);
        if (h.size() > kMaxHistory)
            h.pop_front();
    };
    for (SensorField f : kLinearFields)
        add(f);
    for (SensorField f : kAngleFields)
        add(f);
}
