#ifndef PACKETCOUNTER_H
#define PACKETCOUNTER_H

#include <cstdint>

// Tramas perdidas según el contador de la trama ampliada (ICD §2.3).
struct PacketCounter {
    int64_t received = 0;
    int64_t lost = 0;
    int64_t last = -1;
    double lastS = 0.0;

    // Un contador que retrocede es un reinicio de la aviónica, no una pérdida. Un
    // salto imposible para el tiempo transcurrido (más de 500 tramas por segundo, y
    // 50 de margen) es un contador corrompido: no cuenta ni se toma como referencia.
    void add(int64_t packet, double atS)
    {
        if (packet < 0)
            return;
        ++received;
        const int64_t jump = packet - last;
        if (last >= 0 && jump > 0) {
            if (double(jump) > 50.0 + 500.0 * (atS > lastS ? atS - lastS : 0.0))
                return;
            lost += jump - 1;
        }
        last = packet;
        lastS = atS;
    }
    double lossPercent() const { return received + lost > 0 ? 100.0 * double(lost) / double(received + lost) : 0.0; }
};

#endif // PACKETCOUNTER_H
