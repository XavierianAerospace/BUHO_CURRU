#ifndef TIMELINE_H
#define TIMELINE_H

#include "core/telemetry/SensorData.h"

#include <cstdint>

// Eje de tiempo de las vistas (Etapa 3, DAT-13).
//
// Antes el eje X de las gráficas era el número de muestra, aunque se rotulaba
// «Tiempo (s)»: con el simulador a 5 Hz, la ventana de «5 s» mostraba 1 s. Ahora
// es el tiempo en segundos desde la primera muestra de la línea de tiempo (la
// sesión en vivo o el archivo reproducido), medido con t_rx_mono_ns. Nunca va
// hacia atrás: las gráficas necesitan X ordenado.
class Timeline {
public:
    double secondsFor(const SensorData& d)
    {
        if (!m_started) {
            m_baseNs = d.rxMonoNs;
            m_last = 0.0;
            m_started = true;
        }
        const double t = double(d.rxMonoNs - m_baseNs) / 1e9;
        if (t > m_last)
            m_last = t;
        return m_last;
    }

    // "Reiniciar" o cambio de línea de tiempo: la siguiente muestra es t = 0.
    void reset() { m_started = false; }

private:
    int64_t m_baseNs = 0;
    double m_last = 0.0;
    bool m_started = false;
};

#endif // TIMELINE_H
