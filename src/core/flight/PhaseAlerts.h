#ifndef BUHO_CORE_FLIGHT_PHASEALERTS_H
#define BUHO_CORE_FLIGHT_PHASEALERTS_H

#include "core/flight/FlightTracker.h"
#include "core/quality/RangeChecker.h"

// Alertas de las gráficas según la fase del vuelo.
//
// Los umbrales de RangeChecker son los de un aparato nivelado en tierra: con el
// cohete vertical en la rampa, el cabeceo de 90° salía «Crítico» siempre, y en
// vuelo también la altura y la presión. Una alerta que siempre está encendida no
// avisa de nada. Con la fase conocida:
//   - el cabeceo se compara con el que tenía en la rampa (inclinación), en la
//     rampa y en el ascenso; roll y yaw giran libremente y no se evalúan;
//   - colgado del paracaídas o en tierra la actitud no se evalúa;
//   - la altura (sobre la rampa) y la presión solo se evalúan en tierra.
// Sin fase (sin altura, o los primeros segundos) rigen los umbrales de siempre.
namespace PhaseAlerts {

struct Context {
    FlightPhase phase = FlightPhase::Unknown;
    double tiltDeg = FlightState::kNaN;    // FlightTracker::tiltDeg
    double height = FlightState::kNaN;     // sobre la rampa
    double maxTiltDeg = 30.0;              // flight.maxTiltDeg; 0: sin alerta
};

inline RangeChecker::AlertLevel check(const RangeChecker& ranges, SensorField field, double value, const Context& c)
{
    if (c.phase == FlightPhase::Unknown)
        return ranges.check(field, value);
    const bool grounded = c.phase == FlightPhase::Pad || c.phase == FlightPhase::Landed;
    switch (field) {
    case SensorField::Roll:
    case SensorField::Yaw:
        return RangeChecker::OK;
    case SensorField::Pitch:
        if ((c.phase != FlightPhase::Pad && c.phase != FlightPhase::Ascent) || c.maxTiltDeg <= 0 || !std::isfinite(c.tiltDeg))
            return RangeChecker::OK;
        return c.tiltDeg > 1.5 * c.maxTiltDeg ? RangeChecker::Critical
               : c.tiltDeg > c.maxTiltDeg     ? RangeChecker::Warning
                                              : RangeChecker::OK;
    case SensorField::AltDiff:
        return grounded && std::isfinite(c.height) ? ranges.check(field, c.height) : RangeChecker::OK;
    case SensorField::Pressure:
        return grounded ? ranges.check(field, value) : RangeChecker::OK;
    default:
        return ranges.check(field, value);
    }
}

} // namespace PhaseAlerts

#endif // BUHO_CORE_FLIGHT_PHASEALERTS_H
