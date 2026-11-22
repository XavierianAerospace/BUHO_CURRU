#ifndef LINEFRAMER_H
#define LINEFRAMER_H

#include <QByteArray>
#include <QList>

// Troceado de un flujo de bytes en líneas terminadas en '\n' (Etapa 2, COM-13).
//
// Antes SerialReader acumulaba bytes sin límite si no llegaba '\n' (por ejemplo,
// con los baudios equivocados la memoria crecía sin fin). Ahora una línea de más
// de kMaxLineBytes se descarta hasta el siguiente '\n' y se cuenta; sus primeros
// bytes se entregan aparte para dejarlos en la bitácora cruda.
// Sin dependencias de puerto serie: se prueba directamente.
class LineFramer {
public:
    static constexpr int kMaxLineBytes = 1024;

    struct Result {
        QList<QByteArray> lines;      // completas, con su '\n'
        QList<QByteArray> overlong;   // primeros kMaxLineBytes de cada línea descartada
    };

    Result feed(const QByteArray& chunk);
    void reset();

    quint64 discardedLines() const { return m_discarded; }
    int pendingBytes() const { return int(m_buffer.size()); }

private:
    QByteArray m_buffer;
    bool m_discarding = false;   // dentro de una línea demasiado larga, hasta el '\n'
    quint64 m_discarded = 0;
};

#endif // LINEFRAMER_H
