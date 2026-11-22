#ifndef DATACLEANER_H
#define DATACLEANER_H

#include "core/quality/QualityRules.h"
#include "core/telemetry/SensorData.h"

#include <array>
#include <cstdint>
#include <deque>
#include <string>

// Control de calidad de la telemetría: MARCA, nunca sustituye (Etapa 1: DAT-01,
// DAT-04, DAT-05, DAT-06).
//
// Etapa 3 (ADR-0004, DAT-15): las reglas son configurables (QualityRules) y cada
// marca guarda su motivo:
//   - fuera de rango -> invalidMask (se guarda, no se publica);
//   - tasa excesiva -> rateMask; pico de Hampel -> spikeMask; posición sin fix
//     -> noFixMask. Las tres forman suspectMask (se guarda y se publica).
// El historial solo contiene valores CRUDOS válidos (sin imputaciones) y la tasa
// se mide contra el valor válido anterior del campo. El resultado depende solo
// de las muestras recibidas, en orden, y de sus tiempos de recepción: el mismo
// raw.log con las mismas reglas da las mismas marcas (reproceso determinista).
class DataCleaner {
public:
    DataCleaner() = default;                 // reglas de config/defaults.json
    explicit DataCleaner(const QualityRules& rules) : rules_(rules) {}

    // Cambia las reglas y olvida el historial.
    void setRules(const QualityRules& rules);
    const QualityRules& rules() const { return rules_; }

    // Calcula las máscaras de calidad de `d` sin modificar ningún valor.
    // Devuelve el detalle para errores_sensores.csv (vacío si no hay errores).
    std::string assess(SensorData& d);

    // Olvida el historial (botón "Reiniciar" y cada sesión nueva).
    void reset();

private:
    struct FieldState {
        std::deque<double> history;   // últimos valores válidos (Hampel)
        double previous = 0;          // último valor válido (tasa)
        int64_t previousNs = 0;
        bool hasPrevious = false;
    };

    static std::string errorDetail(const SensorData& d);
    bool spike(const FieldState& state, SensorField f, double x) const;
    bool rateExceeded(const FieldState& state, SensorField f, double x, int64_t ns) const;

    QualityRules rules_;
    std::array<FieldState, static_cast<size_t>(SensorField::Count)> state_{};
};

#endif
