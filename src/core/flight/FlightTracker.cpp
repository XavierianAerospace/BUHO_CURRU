#include "core/flight/FlightTracker.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kSpeedWindowS = 1.0;     // velocidad vertical: recta de 1 s
constexpr double kGroundWindowS = 4.0;    // velocidad sobre el terreno
constexpr double kGapS = 3.0;             // un corte mayor no se interpola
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
    if (m_state.phase == FlightPhase::Pad || m_state.phase == FlightPhase::Unknown) {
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
    m_state.distance = GeoMath::distanceM(m_state.pad, p);
    m_state.bearing = GeoMath::bearingDeg(m_state.pad, p);
    if (!std::isfinite(m_state.maxDistance) || m_state.distance > m_state.maxDistance)
        m_state.maxDistance = m_state.distance;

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
double FlightTracker::slope(double seconds, double* covered) const
{
    if (covered)
        *covered = 0.0;
    if (m_heights.size() < 2)
        return FlightState::kNaN;
    const double end = m_heights.back().t;
    std::size_t first = m_heights.size() - 1;
    while (first > 0 && end - m_heights[first - 1].t <= seconds + 1e-6)
        --first;
    if (m_heights.size() - first < 2)
        first = m_heights.size() - 2;   // telemetría lenta: las dos últimas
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
    if (covered)
        *covered = end - m_heights[first].t;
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

void FlightTracker::updateHeight(const SensorData& s, double t)
{
    const double raw = s.numeric(SensorField::AltDiff);
    if (!std::isfinite(raw))
        return;
    if (!m_heights.empty() && t - m_heights.back().t > kGapS) {
        m_heights.clear();   // tras un corte, la pendiente entre los extremos engañaría
        m_rawCount = 0;
        m_falling = 0;
    }
    // Mediana de 3: un pico de una sola muestra no llega a las fases ni al máximo.
    m_raw[0] = m_raw[1];
    m_raw[1] = m_raw[2];
    m_raw[2] = raw;
    ++m_rawCount;
    const double altitude = m_rawCount >= 3 ? median3(m_raw[0], m_raw[1], m_raw[2]) : raw;
    const double previousT = m_heights.empty() ? t : m_heights.back().t;
    m_heights.push_back({t, altitude, s.rxUtcMs});
    while (m_heights.size() > 2 && t - m_heights[1].t >= std::max(m_rules.landedHoldS, kSpeedWindowS))
        m_heights.pop_front();

    m_state.verticalSpeed = slope(kSpeedWindowS);
    if (!std::isfinite(m_firstS))
        m_firstS = t;

    if (m_state.phase == FlightPhase::Unknown || m_state.phase == FlightPhase::Pad) {
        const bool still = !std::isfinite(m_state.padAltitude)
                           || std::fabs(altitude - m_state.padAltitude) < m_rules.liftoffHeightM / 2;
        if (still) {
            ema(m_state.padAltitude, altitude, t - previousT, kPadTimeConstantS);
            const double pitch = s.numeric(SensorField::Pitch);
            if (std::isfinite(pitch))
                ema(m_state.padPitch, pitch, t - previousT, kPadTimeConstantS);
        }
        if (m_state.phase == FlightPhase::Unknown && t - m_firstS >= m_rules.padSettleS)
            m_state.phase = FlightPhase::Pad;
    }

    m_state.height = altitude - m_state.padAltitude;

    if (m_state.phase == FlightPhase::Pad) {
        m_state.maxHeight = FlightState::kNaN;
        if (m_state.height >= m_rules.liftoffHeightM && m_state.verticalSpeed >= m_rules.liftoffSpeedMps) {
            // El despegue fue antes de confirmarlo: la última muestra aún en la rampa.
            Height start = m_heights.front();
            for (const Height& h : m_heights) {
                if (h.altitude - m_state.padAltitude <= 1.0 + m_rules.liftoffHeightM * 0.05)
                    start = h;
            }
            m_state.phase = FlightPhase::Ascent;
            m_state.liftoffS = start.t;
            m_state.maxHeight = m_state.height;
            m_state.maxVerticalSpeed = m_state.verticalSpeed;
            FlightEvent e = makeEvent(FlightEvent::Type::Liftoff, start.t, 0.0, start.utcMs);
            e.positionKnown = m_state.padKnown;
            e.position = m_state.pad;
            m_events.push_back(e);
        }
        return;
    }

    if (m_state.phase == FlightPhase::Ascent) {
        m_state.maxVerticalSpeed = std::max(m_state.maxVerticalSpeed, m_state.verticalSpeed);
        if (m_state.height >= m_state.maxHeight) {
            m_state.maxHeight = m_state.height;
            m_apogeeS = t;
            m_apogeeUtcMs = s.rxUtcMs;
            m_apogeePosition = m_state.position;
            m_apogeePositionKnown = m_state.positionKnown;
            m_falling = 0;
            return;
        }
        const double drop = std::max(m_rules.apogeeDropM, m_rules.apogeeDropFraction * m_state.maxHeight);
        if (m_state.maxHeight - m_state.height >= drop && m_state.verticalSpeed < 0)
            ++m_falling;
        else
            m_falling = 0;
        if (m_falling < 2)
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
        // Un segundo tramo de ascenso (encendido tardío) sigue contando para el máximo.
        m_state.maxHeight = std::max(m_state.maxHeight, m_state.height);
        m_state.maxDescentSpeed = std::max(m_state.maxDescentSpeed, -m_state.verticalSpeed);
        double covered = 0.0;
        const double trend = slope(m_rules.landedHoldS, &covered);
        // En el apogeo la pendiente media también es cero (sube y baja lo mismo):
        // las dos mitades de la ventana tienen que estar quietas.
        const double middle = m_heights.back().t - covered / 2;
        const auto half = [&](bool first) {
            bool a = false, b = false;
            double sumA = 0, sumB = 0;
            int nA = 0, nB = 0;
            const double from = first ? m_heights.front().t : middle;
            const double quarter = from + covered / 4;
            for (const Height& h : m_heights) {
                if (h.t < from || (first && h.t > middle))
                    continue;
                if (h.t <= quarter) { sumA += h.altitude; ++nA; a = true; }
                else { sumB += h.altitude; ++nB; b = true; }
            }
            return a && b ? std::fabs(sumB / nB - sumA / nA) / (covered / 4) : 1e9;
        };
        if (covered >= m_rules.landedHoldS * 0.95 && std::isfinite(trend)
            && std::fabs(trend) <= m_rules.landedSpeedMps
            && half(true) <= 4 * m_rules.landedSpeedMps && half(false) <= 4 * m_rules.landedSpeedMps) {
            const Height touch = m_heights.front();
            m_state.phase = FlightPhase::Landed;
            m_events.push_back(makeEvent(FlightEvent::Type::Landing, touch.t, m_state.height, touch.utcMs));
        }
    }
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
