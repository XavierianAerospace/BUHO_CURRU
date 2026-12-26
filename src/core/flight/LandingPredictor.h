#ifndef BUHO_CORE_FLIGHT_LANDINGPREDICTOR_H
#define BUHO_CORE_FLIGHT_LANDINGPREDICTOR_H

#include "core/flight/FlightTracker.h"

// Estimación del punto de caída con lo medido en vuelo.
//
// Es una cuenta sencilla y así se presenta en la interfaz: descenso a velocidad
// vertical constante, arrastrado por el viento, sin modelo aerodinámico ni cambio
// de paracaídas a mitad del descenso.
//   - En descenso se usan la velocidad de caída y la velocidad sobre el terreno
//     MEDIDAS (esta última ya lleva dentro el viento).
//   - En ascenso, el resto de la subida es balística desde la velocidad actual y
//     el descenso usa la velocidad de caída y el viento configurados.
//   - En la rampa solo hay estimación si se configuró el apogeo esperado.
// Por encima de kMaxHeightM no se estima: el modelo no vale (misión orbital).
struct LandingInputs {
    double descentRateMps = 6.0;     // con paracaídas (flight.descentRateMps)
    double windSpeedMps = 0.0;       // flight.windSpeedMps
    double windFromDeg = 0.0;        // de dónde viene (flight.windFromDeg)
    double expectedApogeeM = 0.0;    // 0: sin estimación en la rampa
};

struct LandingEstimate {
    enum class Basis { None, Configured, Ballistic, Measured };
    Basis basis = Basis::None;
    GeoMath::Point point;
    double secondsToLanding = FlightState::kNaN;
    double distanceFromPad = FlightState::kNaN;
    double bearingFromPad = FlightState::kNaN;
    double radiusM = FlightState::kNaN;   // incertidumbre: 2 m/s de viento sin conocer + 10 m de GPS
    bool valid() const { return basis != Basis::None; }
};

namespace LandingPredictor {

constexpr double kMaxHeightM = 30000.0;
constexpr double kWindUncertaintyMps = 2.0;
constexpr double kGpsUncertaintyM = 10.0;
constexpr double kMaxFixAgeS = 10.0;   // con una posición más vieja no se estima

LandingEstimate predict(const FlightState& state, const LandingInputs& inputs);

} // namespace LandingPredictor

#endif // BUHO_CORE_FLIGHT_LANDINGPREDICTOR_H
