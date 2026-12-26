#ifndef PACKETCOUNTER_H
#define PACKETCOUNTER_H

#include <cstdint>

// Tramas perdidas según el contador de la trama ampliada (ICD §2.3).
struct PacketCounter {
    int64_t received = 0;
    int64_t lost = 0;
    int64_t last = -1;
    double lastS = 0.0;

    int64_t restart = -1;   // contador más bajo recibido, a la espera de confirmarse

    // Un contador que retrocede es un reinicio de la aviónica, no una pérdida, pero solo
    // si el siguiente continúa desde ahí: uno suelto es un contador al que le faltan
    // cifras. Un salto imposible para el tiempo transcurrido (más de 500 tramas por
    // segundo, y 50 de margen) está corrompido: no cuenta ni sirve de referencia.
    void add(int64_t packet, double atS)
    {
        if (packet < 0)
            return;
        ++received;
        if (last >= 0 && packet < last) {
            const int64_t step = packet - restart;
            if (restart < 0 || step <= 0 || step > 10) {
                restart = packet;
                return;
            }
            last = restart;
            lastS = atS;
        }
        restart = -1;
        if (last >= 0 && packet > last) {
            if (double(packet - last) > 50.0 + 500.0 * (atS > lastS ? atS - lastS : 0.0))
                return;
            lost += packet - last - 1;
        }
        last = packet;
        lastS = atS;
    }
    double lossPercent() const { return received + lost > 0 ? 100.0 * double(lost) / double(received + lost) : 0.0; }
};

#endif // PACKETCOUNTER_H
