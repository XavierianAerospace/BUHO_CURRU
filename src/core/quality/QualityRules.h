#ifndef QUALITYRULES_H
#define QUALITYRULES_H

#include "core/telemetry/SensorData.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <array>
#include <cstddef>

class AppConfig;

// Reglas de calidad de la telemetría (Etapa 3, ADR-0004; DAT-15).
//
// Antes los límites estaban escritos en DataCleaner.cpp. Ahora vienen de la
// sección «quality» de la configuración (config/defaults.json, y se pueden
// cambiar por perfil). Ninguna regla cambia un valor: solo lo marcan.
//   - Rango físico [mín, máx], cerrado: fuera de él el campo es inválido.
//   - Tasa máxima: |Δx|/Δt mayor que maxRate (unidades del campo por segundo)
//     marca rate_exceeded. Δt sale del reloj de recepción y nunca es menor que
//     rateMinDtS (las líneas llegan en ráfagas por USB). 0 = sin regla.
//   - Pico (Hampel): |x − mediana| > k · máx(1,4826 · MAD, spikeFloor) sobre los
//     últimos «window» valores crudos válidos. spikeFloor es la escala mínima, en
//     unidades del campo, para que un valor constante no convierta cualquier
//     cambio en pico. 0 = sin regla.
//   - Sin fix: con menos de minSats satélites, latitud y longitud se marcan
//     no_fix. 0 = sin regla.
// Roll, pitch y yaw usan diferencias circulares. No se usan funciones
// trigonométricas: el resultado es el mismo en cualquier plataforma.
struct FieldRule {
    bool checked = false;   // el campo tiene reglas (los 14 campos medidos)
    double min = 0;
    double max = 0;
    double maxRate = 0;
    double spikeFloor = 0;
};

// Reglas de calidad de una sesión (sección `quality`): rangos, tasas, filtro de
// Hampel y mínimo de satélites; con su SHA-256 para el manifiesto.
class QualityRules {
public:
    // Versión del algoritmo. Cambia si cambia la forma de aplicar las reglas
    // (no los valores, que van en el hash). 1 = Etapa 1 (3σ, límites fijos).
    static constexpr int kAlgorithmVersion = 2;

    // Las de config/defaults.json.
    QualityRules();

    // Sección «quality» completa (la de AppConfig o la de un manifest.json).
    // Si falta algo o no es válido devuelve las reglas por defecto y explica por qué.
    static QualityRules fromJson(const QJsonObject& quality, QStringList* errors = nullptr);
    static QualityRules fromConfig(const AppConfig& config);

    // La sección tal como se aplicó (claves en orden alfabético) y su SHA-256,
    // que identifican las reglas en manifest.json.
    QJsonObject toJson() const { return m_json; }
    QString sha256() const;

    const FieldRule& rule(SensorField f) const { return m_fields[static_cast<size_t>(f)]; }
    static bool isCircular(SensorField f);
    int spikeWindow() const { return m_window; }
    double spikeK() const { return m_k; }
    int minSats() const { return m_minSats; }
    double rateMinDtS() const { return m_minDt; }

private:
    bool parse(const QJsonObject& quality, QStringList* errors);

    std::array<FieldRule, static_cast<size_t>(SensorField::Count)> m_fields{};
    int m_window = 21;
    double m_k = 4;
    int m_minSats = 4;
    double m_minDt = 0.02;
    QJsonObject m_json;
};

#endif // QUALITYRULES_H
