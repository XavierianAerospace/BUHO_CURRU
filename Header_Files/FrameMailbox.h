#ifndef FRAMEMAILBOX_H
#define FRAMEMAILBOX_H

#include <QImage>
#include <QMutex>

#include <cstdint>

// Buzón de video «el último frame gana» (Etapa 5, REN-05; ADR-0011).
//
// Antes cada frame (640×360 RGB, unos 691 KB) viajaba en su propia señal
// encolada hacia la interfaz: si la interfaz se retrasaba, la cola crecía sin
// límite. Ahora el hilo de video deja el frame en el buzón y solo avisa a la
// interfaz cuando el buzón estaba vacío; si llega otro antes de que la
// interfaz lo recoja, reemplaza al anterior, que se cuenta como descartado.
// Memoria por cámara: un frame pendiente, sea cual sea el retraso.
class FrameMailbox {
public:
    struct Stats {
        std::uint64_t offered = 0;     // frames recibidos del decodificador
        std::uint64_t delivered = 0;   // frames entregados a la interfaz
        std::uint64_t dropped = 0;     // reemplazados antes de entregarse
    };

    // Hilo de video. Devuelve true si el buzón estaba vacío: hay que avisar.
    bool put(const QImage& frame);
    // Hilo de la interfaz. false si no hay frame pendiente.
    bool take(QImage* frame);
    Stats stats() const;
    bool pending() const;

private:
    mutable QMutex m_mutex;
    QImage m_frame;
    bool m_full = false;
    Stats m_stats;
};

#endif // FRAMEMAILBOX_H
