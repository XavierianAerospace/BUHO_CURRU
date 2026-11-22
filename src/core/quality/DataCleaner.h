#ifndef DATACLEANER_H
#define DATACLEANER_H

#include "core/telemetry/SensorData.h"

#include <deque>
#include <map>
#include <string>

// Control de calidad de la telemetría.
//
// Etapa 1 (DAT-01, DAT-04, DAT-05, DAT-06): la limpieza MARCA, no sustituye.
//   1. Plausibilidad física por campo -> invalidMask (el valor se conserva y se
//      guarda; no se publica a las vistas).
//   2. Atípico estadístico: |x - media| > 3σ sobre los últimos 50 valores CRUDOS
//      válidos del campo (mínimo 10), con estadística circular para roll, pitch y
//      yaw -> suspectMask (el valor se conserva, se guarda y se publica).
//   3. Registro de errores: mismas reglas que antes (latitud, longitud,
//      satélites ≤ 0, HDOP ≤ 0 o > 20) para errores_sensores.csv.
// El historial nunca se alimenta con valores imputados: no hay realimentación.
class DataCleaner {
public:
    // Calcula invalidMask y suspectMask de `d` sin modificar ningún valor.
    // Devuelve el detalle para errores_sensores.csv (vacío si no hay errores).
    std::string assess(SensorData& d);

    // Olvida el historial estadístico (botón "Reiniciar").
    void reset();

private:
    static uint32_t invalidFields(const SensorData& d);
    static std::string errorDetail(const SensorData& d);
    uint32_t suspectFields(const SensorData& d) const;
    void updateHistory(const SensorData& d);

    std::map<SensorField, std::deque<double>> history_;
    static constexpr size_t kMaxHistory = 50;
    static constexpr size_t kMinHistory = 10;
};

#endif
