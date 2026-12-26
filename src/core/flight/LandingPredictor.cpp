#include "core/flight/LandingPredictor.h"

#include <cmath>

namespace {

constexpr double kGravity = 9.80665;
constexpr double kDeg = 3.14159265358979323846 / 180.0;

struct Drift {          // desplazamiento horizontal en metros
    double east = 0.0;
    double north = 0.0;
    void add(double speed, double towardDeg, double seconds)
    {
        east += speed * std::sin(towardDeg * kDeg) * seconds;
        north += speed * std::cos(towardDeg * kDeg) * seconds;
    }
};

} // namespace

LandingEstimate LandingPredictor::predict(const FlightState& s, const LandingInputs& in)
{
    LandingEstimate out;
    const double windToward = in.windFromDeg + 180.0;
    GeoMath::Point from = s.position;
    Drift drift;
    double seconds = 0.0;
    double stale = 0.0;   // s desde la última posición

    switch (s.phase) {
    case FlightPhase::Pad:
        if (!s.padKnown || in.expectedApogeeM <= 0 || in.expectedApogeeM > kMaxHeightM || in.descentRateMps <= 0)
            return out;
        from = s.pad;
        seconds = std::sqrt(2.0 * in.expectedApogeeM / kGravity) + in.expectedApogeeM / in.descentRateMps;
        drift.add(in.windSpeedMps, windToward, in.expectedApogeeM / in.descentRateMps);
        out.basis = LandingEstimate::Basis::Configured;
        break;
    case FlightPhase::Ascent: {
        if (!s.positionKnown || !std::isfinite(s.height) || !std::isfinite(s.verticalSpeed) || in.descentRateMps <= 0)
            return out;
        const double v = std::max(0.0, s.verticalSpeed);
        const double climbS = v / kGravity;
        const double apogee = s.height + v * v / (2.0 * kGravity);
        if (apogee > kMaxHeightM || apogee <= 0)
            return out;
        if (std::isfinite(s.groundSpeed) && std::isfinite(s.groundTrack))
            drift.add(s.groundSpeed, s.groundTrack, climbS);
        const double fallS = apogee / in.descentRateMps;
        drift.add(in.windSpeedMps, windToward, fallS);
        seconds = climbS + fallS;
        out.basis = LandingEstimate::Basis::Ballistic;
        break;
    }
    case FlightPhase::Descent: {
        if (!s.positionKnown || !std::isfinite(s.height) || s.height > kMaxHeightM)
            return out;
        const double rate = std::isfinite(s.verticalSpeed) && s.verticalSpeed < -1.0 ? -s.verticalSpeed
                                                                                     : in.descentRateMps;
        if (rate <= 0)
            return out;
        seconds = std::max(0.0, s.height) / rate;
        // Sin GPS reciente el cohete ha seguido derivando desde aquella posición.
        stale = std::isfinite(s.nowS) && std::isfinite(s.positionS) ? std::max(0.0, s.nowS - s.positionS) : 0.0;
        if (stale > kMaxFixAgeS)
            return out;
        if (std::isfinite(s.groundSpeed) && std::isfinite(s.groundTrack))
            drift.add(s.groundSpeed, s.groundTrack, seconds + stale);
        else
            drift.add(in.windSpeedMps, windToward, seconds + stale);
        out.basis = LandingEstimate::Basis::Measured;
        break;
    }
    case FlightPhase::Unknown:
    case FlightPhase::Landed:
        return out;
    }

    const double distance = std::hypot(drift.east, drift.north);
    const double bearing = distance > 0 ? std::atan2(drift.east, drift.north) / kDeg : 0.0;
    out.point = GeoMath::destination(from, bearing, distance);
    out.secondsToLanding = seconds;
    out.radiusM = kGpsUncertaintyM + kWindUncertaintyMps * (seconds + stale)
                  + (stale > 2.0 && std::isfinite(s.groundSpeed) ? s.groundSpeed * stale : 0.0);
    if (s.padKnown) {
        out.distanceFromPad = GeoMath::distanceM(s.pad, out.point);
        out.bearingFromPad = GeoMath::bearingDeg(s.pad, out.point);
    }
    return out;
}
