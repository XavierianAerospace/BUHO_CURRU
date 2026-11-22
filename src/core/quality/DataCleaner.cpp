#include "core/quality/DataCleaner.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

// Diferencia angular en [-180, 180): el cruce 359° -> 1° es +2°, no -358° (DAT-06).
// fmod es exacto en IEEE 754: mismo resultado en cualquier plataforma.
double wrap180(double deg)
{
    double x = std::fmod(deg + 180.0, 360.0);
    if (x < 0)
        x += 360.0;
    return x - 180.0;
}

// Mediana de `v` (lo reordena).
double median(std::vector<double>& v)
{
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    return (n % 2 == 1) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

bool outside(double v, double lo, double hi) { return v < lo || v > hi; }

} // namespace

void DataCleaner::setRules(const QualityRules& rules)
{
    rules_ = rules;
    reset();
}

void DataCleaner::reset()
{
    state_ = {};
}

std::string DataCleaner::assess(SensorData& d)
{
    d.invalidMask = 0;
    d.rateMask = 0;
    d.spikeMask = 0;
    d.noFixMask = 0;

    for (int i = 0; i < static_cast<int>(SensorField::Count); ++i) {
        const SensorField f = static_cast<SensorField>(i);
        const FieldRule& rule = rules_.rule(f);
        const double x = d.stored(f);
        if (!rule.checked || !std::isfinite(x))
            continue;   // sin regla, o sin dato: no se evalúa ni se inventa
        if (outside(x, rule.min, rule.max)) {
            d.invalidMask |= fieldBit(f);   // no entra en el historial ni en la tasa
            continue;
        }
        FieldState& state = state_[static_cast<size_t>(i)];
        if (rule.maxRate > 0 && rateExceeded(state, f, x, d.rxMonoNs))
            d.rateMask |= fieldBit(f);
        state.previous = x;
        state.previousNs = d.rxMonoNs;
        state.hasPrevious = true;
        if (rule.spikeFloor > 0) {
            if (int(state.history.size()) >= rules_.spikeWindow() && spike(state, f, x))
                d.spikeMask |= fieldBit(f);
            state.history.push_back(x);
            while (int(state.history.size()) > rules_.spikeWindow())
                state.history.pop_front();
        }
    }

    // Sin fix: la posición se conserva y se publica, marcada.
    const double sats = d.stored(SensorField::Satellites);
    if (rules_.minSats() > 0 && std::isfinite(sats) && !d.isInvalid(SensorField::Satellites)
        && sats < rules_.minSats()) {
        for (SensorField f : {SensorField::Latitude, SensorField::Longitude}) {
            if (std::isfinite(d.stored(f)) && !d.isInvalid(f))
                d.noFixMask |= fieldBit(f);
        }
    }

    d.suspectMask = d.rateMask | d.spikeMask | d.noFixMask;
    return errorDetail(d);
}

// Tasa respecto al valor válido anterior. Sin tiempos de recepción (sesiones
// convertidas de formatos antiguos) no se evalúa.
bool DataCleaner::rateExceeded(const FieldState& state, SensorField f, double x, int64_t ns) const
{
    if (!state.hasPrevious || ns <= 0 || state.previousNs <= 0)
        return false;
    const double dt = std::max(double(ns - state.previousNs) / 1e9, rules_.rateMinDtS());
    const double delta = QualityRules::isCircular(f) ? wrap180(x - state.previous) : x - state.previous;
    return std::fabs(delta) > rules_.rule(f).maxRate * dt;
}

// Hampel sobre los últimos valores crudos válidos. Los ángulos se desenvuelven
// muestra a muestra (cada paso envuelto a [-180, 180)): un giro continuo es una
// rampa aunque la ventana abarque más de media vuelta o cruce 360° -> 0°.
bool DataCleaner::spike(const FieldState& state, SensorField f, double x) const
{
    const bool circular = QualityRules::isCircular(f);
    std::vector<double> work;
    work.reserve(state.history.size());
    for (double v : state.history)
        work.push_back(circular && !work.empty() ? work.back() + wrap180(v - state.history[work.size() - 1]) : v);
    const double current = circular ? work.back() + wrap180(x - state.history.back()) : x;

    const double med = median(work);
    for (double& v : work)
        v = std::fabs(v - med);
    const double mad = median(work);
    const double scale = std::max(1.4826 * mad, rules_.rule(f).spikeFloor);
    return std::fabs(current - med) > rules_.spikeK() * scale;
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
