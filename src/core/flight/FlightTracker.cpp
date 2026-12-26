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
constexpr double kPeriodTimeConstantS = 20.0;   // periodo medio entre tramas
constexpr double kBurstFraction = 0.12;   // tramas más juntas que esto del periodo llegaron retenidas...
constexpr double kHeldPeriods = 1.7;      // ...si antes hubo un hueco de más de estos periodos
constexpr double kBurstSpan = 0.35;       // ...y llegan en menos de esto del hueco que las precede
constexpr double kAwaySpeedMps = 1.5;     // tras un corte, en el aire: caída sostenida...
constexpr double kAwayS = 2.0;            // ...durante este tiempo
constexpr double kHighHoldFactor = 3.0;   // «quieto» lejos del suelo (térmica, árbol): se exige más tiempo
constexpr double kMaxLandingHeightM = 5000.0;   // más alto que esto no hay tierra: es una órbita
constexpr double kUnlandS = 120.0;        // después de tanto en tierra, moverse es que lo recogieron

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
    m_new.clear();
    const double t = double(sample.rxMonoNs) / 1e9;
    if (std::isfinite(m_state.nowS) && t < m_state.nowS)
        return {};   // muestra atrasada: no reescribe lo ya medido
    m_state.nowS = t;
    // Tras un corte en la rampa y a otra altura, quizá ya despegó: la posición de la
    // rampa deja de seguir al cohete hasta que se vea que sigue ahí.
    if (m_state.phase == FlightPhase::Pad && longGap(t)
        && !(std::fabs(sample.numeric(SensorField::AltDiff) - m_state.padAltitude) < m_rules.liftoffHeightM / 2))
        m_away = true;
    updatePosition(sample, t);
    updateHeight(sample, t);
    if (std::isfinite(m_state.liftoffS))
        m_state.tPlusS = std::max(0.0, t - m_state.liftoffS);
    return m_new;
}

void FlightTracker::confirm(const FlightEvent& event)
{
    m_events.push_back(event);
    m_new.push_back(event);
}

// El último evento resultó no serlo: se quita y se avisa a quien ya lo recibió.
void FlightTracker::withdraw(FlightEvent::Type type)
{
    if (m_events.empty() || m_events.back().type != type)
        return;
    FlightEvent e = m_events.back();
    m_events.pop_back();
    e.withdrawn = true;
    m_new.push_back(e);
}

// ¿Ha pasado sin alturas bastante más de lo normal para el ritmo de este enlace?
bool FlightTracker::longGap(double t) const
{
    return std::isfinite(m_lastArrivalS) && t - m_lastArrivalS > std::max(1.0, 4.0 * period());
}

double FlightTracker::period() const
{
    return m_periodCount > 0 ? m_periodTime / m_periodCount : 0.0;
}

// La radio o el USB retienen tramas y las sueltan juntas: llegan a la vez, pero se
// midieron separadas. Se reparten hacia atrás, al ritmo medio y dentro del hueco que
// las precede; si no, un segundo de vuelo parecería ocurrir en un milisegundo.
// Sin ese hueco, o si siguen llegando así de juntas, no estaban retenidas: es que el
// enlace va ahora más deprisa, y vale la hora de llegada.
void FlightTracker::spreadBurst()
{
    const double mean = period(), joined = kBurstFraction * mean;
    std::size_t first = m_heights.size() - 1;
    if (!(m_heights[first].gap < joined))
        return;
    while (first > 0 && m_heights[first].gap < joined)
        --first;
    const std::size_t n = m_heights.size() - first;
    const double end = m_heights.back().arrival, held = m_heights[first].gap;
    const double span = end - m_heights[first].arrival;
    const bool burst = held > kHeldPeriods * mean && span <= kBurstSpan * held;
    const double step = std::min(mean, (held + span) / double(n));
    for (std::size_t i = first; i < m_heights.size(); ++i)
        m_heights[i].t = burst ? end - step * double(m_heights.size() - 1 - i) : m_heights[i].arrival;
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
    if ((m_state.phase == FlightPhase::Pad && !m_away) || (m_state.phase == FlightPhase::Unknown && !m_moving)) {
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
double FlightTracker::slope(double seconds) const
{
    if (m_heights.size() < 2)
        return FlightState::kNaN;
    const double end = m_heights.back().t;
    // Cada altura, con la hora de la muestra de la que salió: la mediana suele dar la
    // anterior, y con una trama perdida por medio la velocidad saldría falseada.
    const auto when = [&](std::size_t i) { return m_heights[i - std::min(i, m_heights[i].source)].t - end; };
    std::size_t first = m_heights.size() - 1;
    while (first > 0 && end - m_heights[first - 1].t <= seconds + 1e-6)
        --first;
    // Dos tramas separadas milisegundos darían miles de m/s: se retrocede hasta
    // cubrir un tiempo útil; si no lo hay, NaN.
    const double newest = when(m_heights.size() - 1);
    while (first > 0 && newest - when(first) < kMinSpanS)
        --first;
    if (newest - when(first) < kMinSpanS)
        return FlightState::kNaN;
    double st = 0, sh = 0;
    const double n = double(m_heights.size() - first);
    for (std::size_t i = first; i < m_heights.size(); ++i) {
        st += when(i);
        sh += m_heights[i].altitude;
    }
    const double mt = st / n, mh = sh / n;
    double num = 0, den = 0;
    for (std::size_t i = first; i < m_heights.size(); ++i) {
        const double dt = when(i) - mt;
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
    e.tPlusS = std::isfinite(m_state.liftoffS) ? std::max(0.0, t - m_state.liftoffS) : FlightState::kNaN;
    e.height = height;
    e.utcMs = utcMs;
    e.positionKnown = m_state.positionKnown;
    e.position = m_state.position;
    return e;
}

// ¿Lleva quieto `seconds`, sin contar nada anterior a `since`? Los tres tercios de la
// ventana tienen que estarlo: en un vaivén la pendiente media también es cero.
bool FlightTracker::steady(double seconds, double limit, double since) const
{
    if (m_heights.size() < 3)
        return false;
    const double end = m_heights.back().t;
    std::size_t first = m_heights.size() - 1;
    while (first > 0 && end - m_heights[first].t < seconds)
        --first;
    const double covered = end - m_heights[first].t;
    if (covered < seconds || m_heights[first].t < since)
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
    if (!std::isfinite(raw)) {
        // Llegan tramas, pero sin altura: la última deja de ser «la actual».
        if (longGap(t))
            m_state.height = m_state.verticalSpeed = FlightState::kNaN;
        return;
    }
    const double gap = std::isfinite(m_lastArrivalS) ? t - m_lastArrivalS : FlightState::kNaN;
    if (longGap(t)) {
        m_gapS = gap;
        m_gapEndS = t;
    }
    if (gap > std::max(kGapS, 4.0 * period())) {   // una baliza lenta en la rampa no es un corte
        m_heights.clear();   // tras un corte, la pendiente entre los extremos engañaría
        m_rawCount = 0;
        m_fallingSince = m_awaySince = FlightState::kNaN;
    }
    if (std::isfinite(gap)) {
        const double keep = std::exp(-std::min(gap, kGapS) / kPeriodTimeConstantS);
        m_periodTime = m_periodTime * keep + std::min(gap, kGapS);
        m_periodCount = m_periodCount * keep + 1;
    }
    m_lastArrivalS = t;
    // Mediana de 3: un pico de una sola muestra no llega a las fases.
    m_raw[0] = m_raw[1];
    m_raw[1] = m_raw[2];
    m_raw[2] = raw;
    ++m_rawCount;
    const double altitude = m_rawCount >= 3 ? median3(m_raw[0], m_raw[1], m_raw[2]) : raw;
    const std::size_t source = altitude == m_raw[2] ? 0 : altitude == m_raw[1] ? 1 : 2;
    m_heights.push_back({t, altitude, s.rxUtcMs, gap, source, t});
    spreadBurst();
    // Se conserva una muestra más vieja que la ventana: con cualquier periodo de
    // trama la ventana queda cubierta entera.
    const double keepS = std::max(m_state.phase == FlightPhase::Descent ? kHighHoldFactor * m_rules.landedHoldS : m_rules.landedHoldS, kReseatS);
    while (m_heights.size() > 2 && t - m_heights[1].t >= keepS)
        m_heights.pop_front();

    m_state.verticalSpeed = slope(kSpeedWindowS);
    const double v = m_state.verticalSpeed;
    if (!std::isfinite(m_firstS))
        m_firstS = t;

    if (m_state.phase == FlightPhase::Unknown || m_state.phase == FlightPhase::Pad)
        settle(s, altitude, t, std::isfinite(gap) ? gap : 0.0);
    const bool padHeight = std::isfinite(m_state.padAltitude);
    const double height = altitude - (padHeight ? m_state.padAltitude : 0.0);
    m_state.height = padHeight ? height : FlightState::kNaN;

    if (m_state.phase == FlightPhase::Pad) {
        // Volvió la señal con el cohete ya cayendo lejos de la rampa. (Subiendo despacio
        // puede ser un vehículo cuesta arriba: eso pide la velocidad de despegue.)
        const bool airborne = m_away && height >= m_rules.liftoffHeightM && v <= -kAwaySpeedMps;
        if (!airborne)
            m_awaySince = FlightState::kNaN;
        else if (!std::isfinite(m_awaySince))
            m_awaySince = t;
        const bool away = airborne && t - m_awaySince >= kAwayS;
        if (height >= m_rules.liftoffHeightM && v >= m_rules.liftoffSpeedMps) {
            m_state.phase = FlightPhase::Ascent;
            m_peak = height;
            m_apogeeS = t;
            m_state.maxHeight = height;
            m_state.maxVerticalSpeed = v;
            confirm(liftoff(v));
        } else if (away) {
            // El despegue y el apogeo ocurrieron sin señal: no se inventan sus horas.
            m_state.phase = FlightPhase::Descent;
            m_descentS = t;
            m_peak = height;
            for (const Height& h : m_heights)
                m_peak = std::max(m_peak, h.altitude - m_state.padAltitude);
            m_state.maxHeight = m_confirmedPeak = m_peak;
            m_state.maxHeightUncertain = true;
            m_state.maxDescentSpeed = -v;
        }
        return;
    }

    if (m_state.phase == FlightPhase::Ascent || m_state.phase == FlightPhase::Descent) {
        double peakS = t;
        const double peak = peakAltitude(&peakS) - (padHeight ? m_state.padAltitude : 0.0);
        const double drop = std::max(m_rules.apogeeDropM, m_rules.apogeeDropFraction * m_peak);
        if (m_state.phase == FlightPhase::Descent && peak > m_confirmedPeak + drop && v > m_rules.liftoffSpeedMps) {
            // Sigue subiendo por encima de aquel «apogeo»: no lo era (o encendió otra etapa).
            m_state.phase = FlightPhase::Ascent;
            m_fallingSince = FlightState::kNaN;
            m_falling = 0;
            withdraw(FlightEvent::Type::Apogee);
        }
        if (peak > m_peak) {
            m_peak = peak;
            m_apogeeS = peakS;
            m_apogeeUtcMs = s.rxUtcMs > 0 ? s.rxUtcMs - int64_t((t - peakS) * 1000) : 0;
            m_apogeePosition = m_state.position;
            m_apogeePositionKnown = m_state.positionKnown;
        }
        // El máximo filtrado va medio segundo por detrás: subiendo, al menos la altura actual.
        const double highest = m_state.phase == FlightPhase::Ascent ? std::max(m_peak, height) : m_peak;
        m_state.maxHeight = padHeight ? highest : FlightState::kNaN;
    }

    if (m_state.phase == FlightPhase::Ascent) {
        if (std::isfinite(v) && !(v <= m_state.maxVerticalSpeed))
            m_state.maxVerticalSpeed = v;
        // «No sube» en vez de «baja»: si la señal volvió con el cohete ya en tierra, su
        // velocidad es cero y el apogeo quedó atrás igualmente.
        const double drop = std::max(m_rules.apogeeDropM, m_rules.apogeeDropFraction * m_peak);
        if (m_peak - height < drop || !(v < m_rules.landedSpeedMps)) {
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
        m_descentS = t;
        m_confirmedPeak = m_peak;
        m_state.maxDescentSpeed = std::max(0.0, -v);
        FlightEvent e = makeEvent(FlightEvent::Type::Apogee, m_apogeeS, m_state.maxHeight = padHeight ? m_peak : FlightState::kNaN, m_apogeeUtcMs);
        e.positionKnown = m_apogeePositionKnown;
        e.position = m_apogeePosition;
        // Sin señal justo después (o justo antes) del máximo: el real pudo ser mayor.
        if (std::isfinite(m_gapEndS) && m_gapEndS >= m_apogeeS - kPeakWindowS)
            e.uncertaintyS = m_gapS;
        m_state.maxHeightUncertain = e.uncertaintyS > 0;
        confirm(e);
        return;
    }

    if (m_state.phase == FlightPhase::Descent) {
        if (std::isfinite(v) && !(-v <= m_state.maxDescentSpeed))
            m_state.maxDescentSpeed = -v;
        // Desde que se confirmó la caída: en torno al apogeo también está «quieto».
        const bool high = padHeight && height > std::max(30.0, 0.1 * m_peak);
        const double hold = m_rules.landedHoldS * (high ? kHighHoldFactor : 1.0);
        if (!(padHeight && height > kMaxLandingHeightM) && steady(m_rules.landedHoldS, m_rules.landedSpeedMps, m_descentS)
            && (!high || steady(hold, m_rules.landedSpeedMps, m_descentS))) {
            const Height* touch = &m_heights.back();
            for (const Height& h : m_heights) {
                if (t - h.t <= hold) {
                    touch = &h;
                    break;
                }
            }
            m_state.phase = FlightPhase::Landed;
            m_landedS = t;
            m_landedAltitude = altitude;
            m_awaySince = FlightState::kNaN;
            confirm(makeEvent(FlightEvent::Type::Landing, touch->t, m_state.height, touch->utcMs));
        }
        return;
    }

    if (m_state.phase == FlightPhase::Landed && t - m_landedS < kUnlandS) {
        // Sigue bajando: se había quedado quieto en el aire, no en tierra.
        if (!(m_landedAltitude - altitude > 10.0 && v < -1.0)) {
            m_awaySince = FlightState::kNaN;
            return;
        }
        if (!std::isfinite(m_awaySince))
            m_awaySince = t;
        if (t - m_awaySince < kAwayS)
            return;
        m_state.phase = FlightPhase::Descent;
        m_descentS = t;
        withdraw(FlightEvent::Type::Landing);
    }
}

// El despegue fue antes de confirmarlo: en la última muestra aún en la rampa. Si justo
// entonces no había señal, se estima entre esa y la siguiente (acelerando desde
// parado, h = v·t/2) y se dice cuánto puede fallar.
FlightEvent FlightTracker::liftoff(double v)
{
    const double onPad = 1.0 + m_rules.liftoffHeightM * 0.05;
    double from = m_lastPadS, at = m_lastPadS;
    int64_t utc = m_lastPadUtcMs;
    std::size_t next = 0;
    for (std::size_t i = 0; i + 1 < m_heights.size(); ++i) {
        if (m_heights[i].altitude - m_state.padAltitude <= onPad) {
            from = at = m_heights[i].t;
            utc = m_heights[i].utcMs;
            next = i + 1;
        }
    }
    const Height& seen = m_heights[next];
    if (!std::isfinite(from))
        from = at = seen.t;
    m_state.liftoffUncertaintyS = 0.0;
    if (seen.t - from > std::max(1.0, 4.0 * period())) {
        at = std::clamp(seen.t - 2.0 * (seen.altitude - m_state.padAltitude) / v, from, seen.t);
        utc = seen.utcMs > 0 ? seen.utcMs - int64_t((seen.t - at) * 1000) : 0;
        m_state.liftoffUncertaintyS = seen.t - from;
    }
    m_state.liftoffS = at;
    FlightEvent e = makeEvent(FlightEvent::Type::Liftoff, at, 0.0, utc);
    e.uncertaintyS = m_state.liftoffUncertaintyS;
    e.positionKnown = m_state.padKnown;
    e.position = m_state.pad;
    return e;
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
                m_peak = m_confirmedPeak = altitude;
                m_apogeeS = t;
                m_descentS = t;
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
                                                   : t - m_lastPadS >= kReseatS && std::fabs(v) < 2 * kSteadyMps && steady(kReseatS, kSteadyMps, m_firstS)) {
        // (El arranque de un despegue, que en la media de 5 s aún parece quieto, se
        // descarta por la velocidad del último segundo y porque hace menos de 5 s que
        // se estaba a la altura de antes.)
        // Primera referencia (ya filtrada), o altura estable en otro valor: el
        // barómetro se puso a cero, o el cohete se llevó a otro sitio.
        m_state.padAltitude = altitude;
        m_state.padPitch = pitch;
    }
    if (std::isfinite(m_state.padAltitude) && std::fabs(altitude - m_state.padAltitude) < m_rules.liftoffHeightM / 2) {
        m_away = false;
        m_lastPadS = t;
        m_lastPadUtcMs = s.rxUtcMs;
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
