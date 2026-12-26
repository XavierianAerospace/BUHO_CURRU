#include "core/flight/FlightTracker.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kSpeedWindowS = 1.0;     // velocidad vertical: recta de 1 s
constexpr double kGroundWindowS = 4.0;    // velocidad sobre el terreno
constexpr double kMinSpanS = 0.4;         // menos tiempo no da una velocidad fiable
constexpr double kGapS = 3.0;             // un corte mayor no se interpola
constexpr double kPeakWindowS = 1.0;      // máximo: mediana de 1 s
constexpr double kFallS = 1.0;            // el apogeo exige una caída sostenida
constexpr double kReseatS = 5.0;          // altura estable y distinta: nueva referencia de la rampa
constexpr double kSteadyMps = 1.0;
constexpr double kPadTimeConstantS = 10.0;

double median3(double a, double b, double c)
{
    return std::max(std::min(a, b), std::min(std::max(a, b), c));
}

// Media móvil exponencial: sigue la rampa despacio.
void ema(double& mean, double value, double dt, double tau)
{
    if (!std::isfinite(mean)) {
        mean = value;
        return;
    }
    const double a = 1.0 - std::exp(-std::max(0.0, dt) / tau);
    mean += a * (value - mean);
}

} // namespace

void FlightTracker::reset()
{
    *this = FlightTracker(m_rules);
}

std::vector<FlightEvent> FlightTracker::update(const SensorData& sample)
{
    const std::size_t before = m_events.size();
    const double t = double(sample.rxMonoNs) / 1e9;
    if (std::isfinite(m_state.nowS) && t < m_state.nowS)
        return {};   // muestra atrasada: no reescribe lo ya medido
    m_state.nowS = t;
    updatePosition(sample, t);
    updateHeight(sample, t);
    if (std::isfinite(m_state.liftoffS))
        m_state.tPlusS = t - m_state.liftoffS;
    return std::vector<FlightEvent>(m_events.begin() + long(before), m_events.end());
}

void FlightTracker::updatePosition(const SensorData& s, double t)
{
    const double lat = s.numeric(SensorField::Latitude);
    const double lon = s.numeric(SensorField::Longitude);
    // Sin satélites suficientes (no_fix) la posición no es de fiar para recuperar.
    if (!std::isfinite(lat) || !std::isfinite(lon) || (lat == 0.0 && lon == 0.0)
        || (s.noFixMask & fieldBit(SensorField::Latitude)))
        return;
    const GeoMath::Point p{lat, lon};
    if (m_state.phase == FlightPhase::Pad || (m_state.phase == FlightPhase::Unknown && !m_moving)) {
        if (!m_state.padKnown) {
            m_state.pad = p;
            m_state.padKnown = true;
        } else if (GeoMath::distanceM(m_state.pad, p) > 200.0) {
            m_state.pad = p;   // el cohete se llevó a otro sitio, o el GPS se asentó
        } else {
            const double dt = std::isfinite(m_state.positionS) ? t - m_state.positionS : 0.0;
            ema(m_state.pad.latitude, lat, dt, kPadTimeConstantS);
            ema(m_state.pad.longitude, lon, dt, kPadTimeConstantS);
        }
    }
    m_state.position = p;
    m_state.positionKnown = true;
    m_state.positionS = t;
    m_state.positionUtcMs = s.rxUtcMs;
    // Sin GPS en la rampa no hay desde dónde medir.
    if (m_state.padKnown) {
        m_state.distance = GeoMath::distanceM(m_state.pad, p);
        m_state.bearing = GeoMath::bearingDeg(m_state.pad, p);
        if (!std::isfinite(m_state.maxDistance) || m_state.distance > m_state.maxDistance)
            m_state.maxDistance = m_state.distance;
    }

    if (!m_fixes.empty() && t - m_fixes.back().t > kGapS)
        m_fixes.clear();
    m_fixes.push_back({t, p});
    while (m_fixes.size() > 2 && t - m_fixes[1].t >= kGroundWindowS)
        m_fixes.pop_front();
    const double span = t - m_fixes.front().t;
    if (span >= 1.0) {
        const double d = GeoMath::distanceM(m_fixes.front().point, p);
        m_state.groundSpeed = d / span;
        m_state.groundTrack = GeoMath::bearingDeg(m_fixes.front().point, p);
    } else {
        m_state.groundSpeed = m_state.groundTrack = FlightState::kNaN;
    }
}

// Pendiente (m/s) de la recta de mínimos cuadrados de los últimos `seconds`.
double FlightTracker::slope(double seconds, bool* uneven) const
{
    if (uneven)
        *uneven = false;
    if (m_heights.size() < 2)
        return FlightState::kNaN;
    const double end = m_heights.back().t;
    std::size_t first = m_heights.size() - 1;
    while (first > 0 && end - m_heights[first - 1].t <= seconds + 1e-6)
        --first;
    // Las tramas llegan a ráfagas (radio, USB): dos separadas milisegundos darían
    // miles de m/s. Se retrocede hasta cubrir un tiempo útil; si no lo hay, NaN.
    while (first > 0 && end - m_heights[first].t < kMinSpanS)
        --first;
    if (end - m_heights[first].t < kMinSpanS)
        return FlightState::kNaN;
    if (uneven) {
        // Una ráfaga: tramas pegadas (menos del 10 % del intervalo medio) que en
        // realidad se midieron separadas; la altura salta sin que pase el tiempo.
        double narrowest = end - m_heights[first].t;
        for (std::size_t i = first + 1; i < m_heights.size(); ++i)
            narrowest = std::min(narrowest, m_heights[i].t - m_heights[i - 1].t);
        *uneven = narrowest < 0.1 * (end - m_heights[first].t) / double(m_heights.size() - 1 - first);
    }
    double st = 0, sh = 0;
    const double n = double(m_heights.size() - first);
    for (std::size_t i = first; i < m_heights.size(); ++i) {
        st += m_heights[i].t - end;
        sh += m_heights[i].altitude;
    }
    const double mt = st / n, mh = sh / n;
    double num = 0, den = 0;
    for (std::size_t i = first; i < m_heights.size(); ++i) {
        const double dt = m_heights[i].t - end - mt;
        num += dt * (m_heights[i].altitude - mh);
        den += dt * dt;
    }
    return den > 0 ? num / den : FlightState::kNaN;
}

FlightEvent FlightTracker::makeEvent(FlightEvent::Type type, double t, double height, int64_t utcMs) const
{
    FlightEvent e;
    e.type = type;
    e.atS = t;
    e.tPlusS = std::isfinite(m_state.liftoffS) ? t - m_state.liftoffS : 0.0;
    e.height = height;
    e.utcMs = utcMs;
    e.positionKnown = m_state.positionKnown;
    e.position = m_state.position;
    return e;
}

// ¿Lleva quieto `seconds`? Las dos mitades de la ventana tienen que estarlo: en el
// apogeo la pendiente media también es cero (sube y baja lo mismo).
bool FlightTracker::steady(double seconds, double limit) const
{
    if (m_heights.size() < 3)
        return false;
    const double end = m_heights.back().t;
    std::size_t first = m_heights.size() - 1;
    while (first > 0 && end - m_heights[first].t < seconds)
        --first;
    const double covered = end - m_heights[first].t;
    if (covered < seconds)
        return false;
    const auto mean = [&](double from, double to, double* at) {
        double sum = 0, when = 0;
        int n = 0;
        for (std::size_t i = first; i < m_heights.size(); ++i) {
            const double age = m_heights[i].t - m_heights[first].t;
            if (age < from || age > to)
                continue;
            sum += m_heights[i].altitude;
            when += age;
            ++n;
        }
        *at = n ? when / n : 0;
        return n ? sum / n : FlightState::kNaN;
    };
    double ta = 0, tb = 0, tc = 0;
    const double third = covered / 3;
    const double a = mean(0, third, &ta), b = mean(third, 2 * third, &tb), c = mean(2 * third, covered, &tc);
    if (!std::isfinite(a) || !std::isfinite(c) || tc - ta <= 0)
        return false;
    if (std::fabs(c - a) / (tc - ta) > limit)
        return false;
    return !std::isfinite(b)
           || (std::fabs(b - a) / std::max(1e-3, tb - ta) <= 4 * limit && std::fabs(c - b) / std::max(1e-3, tc - tb) <= 4 * limit);
}

// Altura representativa del último segundo: un golpe del barómetro de unas décimas
// (transónico, eyección) no llega a la altura máxima.
double FlightTracker::peakAltitude(double* atS) const
{
    std::vector<double> window;
    const double end = m_heights.back().t;
    double from = end;
    for (auto it = m_heights.rbegin(); it != m_heights.rend() && end - it->t <= kPeakWindowS + 1e-6; ++it) {
        window.push_back(it->altitude);
        from = it->t;
    }
    *atS = (from + end) / 2;
    if (window.size() < 5) {      // telemetría lenta: ya filtrada por la mediana de 3
        *atS = end;
        return m_heights.back().altitude;
    }
    std::nth_element(window.begin(), window.begin() + long(window.size() / 2), window.end());
    return window[window.size() / 2];
}

void FlightTracker::updateHeight(const SensorData& s, double t)
{
    const double raw = s.numeric(SensorField::AltDiff);
    if (!std::isfinite(raw))
        return;
    if (!m_heights.empty() && t - m_heights.back().t > kGapS) {
        m_heights.clear();   // tras un corte, la pendiente entre los extremos engañaría
        m_rawCount = 0;
        m_fallingSince = FlightState::kNaN;
    }
    // Mediana de 3: un pico de una sola muestra no llega a las fases.
    m_raw[0] = m_raw[1];
    m_raw[1] = m_raw[2];
    m_raw[2] = raw;
    ++m_rawCount;
    const double altitude = m_rawCount >= 3 ? median3(m_raw[0], m_raw[1], m_raw[2]) : raw;
    const double previousT = m_heights.empty() ? t : m_heights.back().t;
    m_heights.push_back({t, altitude, s.rxUtcMs});
    // Se conserva una muestra más vieja que la ventana: con cualquier periodo de
    // trama la ventana queda cubierta entera.
    while (m_heights.size() > 2 && t - m_heights[1].t >= std::max(m_rules.landedHoldS, kReseatS))
        m_heights.pop_front();

    bool uneven = false;   // tramas a ráfagas: la velocidad vale poco y no cuenta para los máximos
    m_state.verticalSpeed = slope(kSpeedWindowS, &uneven);
    if (!std::isfinite(m_firstS))
        m_firstS = t;

    if (m_state.phase == FlightPhase::Unknown || m_state.phase == FlightPhase::Pad)
        settle(s, altitude, t, t - previousT);
    const bool padHeight = std::isfinite(m_state.padAltitude);
    const double height = altitude - (padHeight ? m_state.padAltitude : 0.0);
    m_state.height = padHeight ? height : FlightState::kNaN;

    if (m_state.phase == FlightPhase::Pad) {
        if (height >= m_rules.liftoffHeightM && m_state.verticalSpeed >= m_rules.liftoffSpeedMps) {
            // El despegue fue antes de confirmarlo: la última muestra aún en la rampa.
            Height start = m_heights.front();
            for (const Height& h : m_heights) {
                if (h.altitude - m_state.padAltitude <= 1.0 + m_rules.liftoffHeightM * 0.05)
                    start = h;
            }
            m_state.phase = FlightPhase::Ascent;
            m_state.liftoffS = start.t;
            m_peak = height;
            m_apogeeS = t;
            m_state.maxHeight = height;
            m_state.maxVerticalSpeed = m_state.verticalSpeed;
            FlightEvent e = makeEvent(FlightEvent::Type::Liftoff, start.t, 0.0, start.utcMs);
            e.positionKnown = m_state.padKnown;
            e.position = m_state.pad;
            m_events.push_back(e);
        }
        return;
    }

    if (m_state.phase == FlightPhase::Ascent || m_state.phase == FlightPhase::Descent) {
        double peakS = t;
        const double peak = peakAltitude(&peakS) - (padHeight ? m_state.padAltitude : 0.0);
        const double drop = std::max(m_rules.apogeeDropM, m_rules.apogeeDropFraction * m_peak);
        if (m_state.phase == FlightPhase::Descent && peak > m_peak + drop && m_state.verticalSpeed > m_rules.liftoffSpeedMps) {
            // Sigue subiendo por encima de aquel «apogeo»: no lo era (o encendió otra etapa).
            m_state.phase = FlightPhase::Ascent;
            if (!m_events.empty() && m_events.back().type == FlightEvent::Type::Apogee)
                m_events.pop_back();
        }
        if (peak > m_peak) {
            m_peak = peak;
            m_apogeeS = peakS;
            m_apogeeUtcMs = s.rxUtcMs > 0 ? s.rxUtcMs - int64_t((t - peakS) * 1000) : 0;
            m_apogeePosition = m_state.position;
            m_apogeePositionKnown = m_state.positionKnown;
        }
        m_state.maxHeight = padHeight ? m_peak : FlightState::kNaN;
    }

    if (m_state.phase == FlightPhase::Ascent) {
        if (!uneven && std::isfinite(m_state.verticalSpeed) && !(m_state.verticalSpeed <= m_state.maxVerticalSpeed))
            m_state.maxVerticalSpeed = m_state.verticalSpeed;
        const double drop = std::max(m_rules.apogeeDropM, m_rules.apogeeDropFraction * m_peak);
        if (m_peak - height < drop || !(m_state.verticalSpeed < 0)) {
            m_fallingSince = FlightState::kNaN;
            m_falling = 0;
            return;
        }
        if (!std::isfinite(m_fallingSince))
            m_fallingSince = t;
        ++m_falling;
        if (m_falling < 2 || t - m_fallingSince < kFallS)
            return;
        m_state.phase = FlightPhase::Descent;
        m_state.maxDescentSpeed = std::max(0.0, -m_state.verticalSpeed);
        FlightEvent e = makeEvent(FlightEvent::Type::Apogee, m_apogeeS, m_state.maxHeight, m_apogeeUtcMs);
        e.positionKnown = m_apogeePositionKnown;
        e.position = m_apogeePosition;
        m_events.push_back(e);
        return;
    }

    if (m_state.phase == FlightPhase::Descent) {
        if (!uneven && std::isfinite(m_state.verticalSpeed) && !(-m_state.verticalSpeed <= m_state.maxDescentSpeed))
            m_state.maxDescentSpeed = -m_state.verticalSpeed;
        if (steady(m_rules.landedHoldS, m_rules.landedSpeedMps)) {
            const Height touch = m_heights.front();
            m_state.phase = FlightPhase::Landed;
            m_events.push_back(makeEvent(FlightEvent::Type::Landing, touch.t, m_state.height, touch.utcMs));
        }
    }
}

// En tierra: fija y sigue la referencia de la rampa. La aplicación también puede
// abrirse con el cohete en el aire: entonces no hay rampa que medir.
void FlightTracker::settle(const SensorData& s, double altitude, double t, double dt)
{
    const double v = m_state.verticalSpeed;
    if (m_state.phase == FlightPhase::Unknown) {
        const double limit = std::max(3.0, m_rules.liftoffSpeedMps * 0.6);
        m_moving = std::isfinite(v) && std::fabs(v) > limit;
        if (!m_moving) {
            m_movingSince = FlightState::kNaN;
        } else {
            if (!std::isfinite(m_movingSince))
                m_movingSince = t;
            if (t - m_movingSince >= 3.0) {
                m_state.phase = v > 0 ? FlightPhase::Ascent : FlightPhase::Descent;
                m_state.padKnown = false;
                m_state.padAltitude = m_state.padPitch = FlightState::kNaN;
                m_state.distance = m_state.bearing = m_state.maxDistance = FlightState::kNaN;
                m_state.maxVerticalSpeed = v > 0 ? v : FlightState::kNaN;
                m_state.maxDescentSpeed = v < 0 ? -v : FlightState::kNaN;
                m_peak = altitude;
                m_apogeeS = t;
            }
            return;
        }
    }
    const double pitch = s.numeric(SensorField::Pitch);
    const bool near = std::isfinite(m_state.padAltitude) && std::fabs(altitude - m_state.padAltitude) < m_rules.liftoffHeightM / 2;
    if (near) {
        ema(m_state.padAltitude, altitude, dt, kPadTimeConstantS);
        if (std::isfinite(pitch))
            ema(m_state.padPitch, pitch, dt, kPadTimeConstantS);
    } else if (!std::isfinite(m_state.padAltitude) ? m_rawCount >= 3
                                                   : std::fabs(v) < 2 * kSteadyMps && steady(kReseatS, kSteadyMps)) {
        // (La velocidad del último segundo descarta el arranque de un despegue, que
        // en la media de 5 s aún parece quieto.)
        // Primera referencia (ya filtrada), o altura estable en otro valor: el
        // barómetro se puso a cero, o el cohete se llevó a otro sitio.
        m_state.padAltitude = altitude;
        m_state.padPitch = pitch;
    }
    if (m_state.phase == FlightPhase::Unknown && std::isfinite(m_state.padAltitude) && t - m_firstS >= m_rules.padSettleS)
        m_state.phase = FlightPhase::Pad;
}

bool FlightTracker::setPadHere()
{
    if (m_state.phase != FlightPhase::Pad && m_state.phase != FlightPhase::Unknown)
        return false;
    if (!m_state.positionKnown && m_heights.empty())
        return false;
    if (m_state.positionKnown) {
        m_state.pad = m_state.position;
        m_state.padKnown = true;
        m_state.distance = 0.0;
        m_state.maxDistance = 0.0;
    }
    if (!m_heights.empty()) {
        m_state.padAltitude = m_heights.back().altitude;
        m_state.height = 0.0;
    }
    return true;
}

double FlightTracker::tiltDeg(const SensorData& sample) const
{
    const double pitch = sample.numeric(SensorField::Pitch);
    if (!std::isfinite(pitch) || !std::isfinite(m_state.padPitch))
        return FlightState::kNaN;
    double d = std::fmod(std::fabs(pitch - m_state.padPitch), 360.0);
    return d > 180.0 ? 360.0 - d : d;
}
