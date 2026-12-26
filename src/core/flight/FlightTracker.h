#ifndef BUHO_CORE_FLIGHT_FLIGHTTRACKER_H
#define BUHO_CORE_FLIGHT_FLIGHTTRACKER_H

#include "core/flight/GeoMath.h"
#include "core/telemetry/SensorData.h"

#include <cstdint>
#include <deque>
#include <limits>
#include <vector>

// Fases del vuelo a partir de la telemetría recibida (modo vuelo).
//
// Todo sale de la trama: la altura (AltDiff), la posición GPS y la hora de
// recepción. Lo que no se puede calcular queda en NaN y la interfaz muestra «—»;
// nunca se inventa un valor.
//
//   Unknown  sin altura válida suficiente todavía. Si los primeros datos ya vienen en
//            movimiento (aplicación abierta en pleno vuelo) se pasa a Ascent o
//            Descent sin rampa: altura y distancia quedan sin dato
//   Pad      en la rampa: se promedian su altura, su posición y su cabeceo
//   Ascent   desde el despegue hasta el apogeo
//   Descent  desde el apogeo hasta el aterrizaje
//   Landed   sin movimiento vertical sostenido después del descenso
//
// Las fases solo avanzan, salvo un apogeo o un aterrizaje que resultan no serlo: el evento
// se retira y se avisa. Un vuelo nuevo empieza con reset() («Reiniciar»).
enum class FlightPhase { Unknown = 0, Pad, Ascent, Descent, Landed };

// Umbrales (AppConfig: flight.*).
struct FlightRules {
    double liftoffHeightM = 15.0;   // altura sobre la rampa que confirma el despegue
    double liftoffSpeedMps = 5.0;   // y velocidad vertical mínima en ese momento
    double apogeeDropM = 5.0;       // caída desde el máximo, sostenida 1 s, que confirma el apogeo
    double apogeeDropFraction = 0.005;   // o este tanto del máximo, si es mayor
    double landedSpeedMps = 0.5;    // quieto: velocidad vertical menor...
    double landedHoldS = 8.0;       // ...durante este tiempo
    double padSettleS = 2.0;        // datos en la rampa antes de fijar la referencia
};

struct FlightState {
    static constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

    FlightPhase phase = FlightPhase::Unknown;
    double nowS = kNaN;             // reloj de la última muestra (s)
    double liftoffS = kNaN;         // reloj del despegue
    double liftoffUncertaintyS = 0.0;   // >0: no había señal al despegar; la hora puede fallar esto
    double tPlusS = kNaN;           // tiempo desde el despegue
    double height = kNaN;           // m sobre la rampa
    double maxHeight = kNaN;        // m sobre la rampa (desde la rampa)
    bool maxHeightUncertain = false;    // sin señal en el máximo: el real pudo ser mayor
    double verticalSpeed = kNaN;    // m/s, positiva hacia arriba
    double maxVerticalSpeed = kNaN; // m/s, en el ascenso
    double maxDescentSpeed = kNaN;  // m/s, positiva hacia abajo
    double groundSpeed = kNaN;      // m/s sobre el terreno
    double groundTrack = kNaN;      // rumbo del movimiento, grados

    bool padKnown = false;          // hay posición de la rampa
    GeoMath::Point pad;
    double padAltitude = kNaN;      // AltDiff en la rampa
    double padPitch = kNaN;         // cabeceo en la rampa: referencia de la inclinación

    bool positionKnown = false;     // última posición válida recibida
    GeoMath::Point position;
    double positionS = kNaN;        // reloj de esa posición
    int64_t positionUtcMs = 0;      // hora de recepción (0: no se conoce)
    double distance = kNaN;         // m de la rampa a la última posición
    double bearing = kNaN;          // rumbo de la rampa a la última posición
    double maxDistance = kNaN;

    bool inFlight() const { return phase == FlightPhase::Ascent || phase == FlightPhase::Descent; }
};

struct FlightEvent {
    enum class Type { Liftoff, Apogee, Landing };
    Type type = Type::Liftoff;
    double atS = 0.0;               // reloj de la muestra
    double tPlusS = FlightState::kNaN;  // NaN: no se conoce el despegue
    double height = 0.0;            // m sobre la rampa
    double uncertaintyS = 0.0;      // >0: sin señal en ese momento (hora y altura aproximadas)
    bool withdrawn = false;         // devuelto por update(): aquel evento resultó no serlo
    int64_t utcMs = 0;
    bool positionKnown = false;
    GeoMath::Point position;
};

class FlightTracker {
public:
    explicit FlightTracker(const FlightRules& rules = FlightRules()) : m_rules(rules) {}

    void setRules(const FlightRules& rules) { m_rules = rules; }
    const FlightRules& rules() const { return m_rules; }

    // Procesa una muestra; devuelve los eventos que confirma o retira (casi siempre, ninguno).
    std::vector<FlightEvent> update(const SensorData& sample);
    void reset();

    // Fija la rampa en la última posición y altura conocidas (la aplicación se
    // abrió con el cohete ya en otro sitio, o el GPS tardó en asentarse). Solo en
    // la rampa o sin fase: en vuelo cambiaría la referencia de lo ya medido.
    bool setPadHere();

    const FlightState& state() const { return m_state; }
    const std::vector<FlightEvent>& events() const { return m_events; }

    // Inclinación respecto a la actitud en la rampa (grados), o NaN. No depende de
    // qué ángulo use la aviónica para «vertical»: la referencia se mide.
    double tiltDeg(const SensorData& sample) const;

private:
    struct Height { double t; double altitude; int64_t utcMs; double gap; std::size_t source; double arrival; };   // gap: desde la llegada anterior;
                                             // source: cuántas muestras atrás se midió esa altura
    struct Fix { double t; GeoMath::Point point; };

    void updatePosition(const SensorData& sample, double t);
    void updateHeight(const SensorData& sample, double t);
    void settle(const SensorData& sample, double altitude, double t, double dt);
    double slope(double seconds) const;
    bool steady(double seconds, double limitMps, double sinceS) const;
    void spreadBurst();
    double period() const;
    bool longGap(double t) const;
    FlightEvent liftoff(double verticalSpeed);
    void confirm(const FlightEvent& event);
    void withdraw(FlightEvent::Type type);
    double peakAltitude(double* atS) const;
    FlightEvent makeEvent(FlightEvent::Type type, double t, double height, int64_t utcMs) const;

    FlightRules m_rules;
    FlightState m_state;
    std::vector<FlightEvent> m_events;
    std::deque<Height> m_heights;    // alturas filtradas recientes
    std::deque<Fix> m_fixes;         // posiciones recientes
    double m_raw[3] = {0, 0, 0};     // últimas alturas crudas (mediana de 3)
    int m_rawCount = 0;
    double m_firstS = FlightState::kNaN;
    double m_apogeeS = 0.0;
    int64_t m_apogeeUtcMs = 0;
    GeoMath::Point m_apogeePosition;
    bool m_apogeePositionKnown = false;
    double m_peak = 0.0;             // máximo robusto sobre la referencia (o AltDiff, sin rampa)
    int m_falling = 0;               // muestras seguidas por debajo del máximo...
    double m_fallingSince = FlightState::kNaN;   // ...y desde cuándo
    bool m_moving = false;           // sin fase aún, pero ya en movimiento
    double m_movingSince = FlightState::kNaN;
    std::vector<FlightEvent> m_new;  // confirmados o retirados con esta muestra
    double m_lastArrivalS = FlightState::kNaN;
    double m_periodTime = 0.0, m_periodCount = 0.0;
    double m_gapS = 0.0;             // último corte: duración y final
    double m_gapEndS = FlightState::kNaN;
    bool m_away = false;             // en la rampa, pero tras un corte ya no a su altura
    double m_awaySince = FlightState::kNaN;
    double m_lastPadS = FlightState::kNaN;   // última muestra a la altura de la rampa
    int64_t m_lastPadUtcMs = 0;
    double m_descentS = FlightState::kNaN;   // confirmación de la caída
    double m_confirmedPeak = 0.0;            // y el máximo de entonces
    double m_landedS = 0.0, m_landedAltitude = 0.0;
};

#endif // BUHO_CORE_FLIGHT_FLIGHTTRACKER_H
