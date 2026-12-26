#include "core/telemetry/LineFramer.h"

LineFramer::Result LineFramer::feed(const QByteArray& chunk)
{
    Result out;
    m_buffer.append(chunk);
    for (;;) {
        const qsizetype nl = m_buffer.indexOf('\n');
        if (nl < 0) {
            if (!m_discarding && m_buffer.size() > kMaxLineBytes) {
                // Línea demasiado larga sin terminar: se descarta lo acumulado y el
                // resto hasta el próximo '\n'.
                out.overlong << m_buffer.left(kMaxLineBytes);
                ++m_discarded;
                m_discarding = true;
            }
            if (m_discarding)
                m_buffer.clear();
            break;
        }
        QByteArray line = m_buffer.left(nl + 1);
        m_buffer.remove(0, nl + 1);
        if (m_discarding) {
            m_discarding = false;   // fin de la línea ya descartada
            m_syncing = false;
            continue;
        }
        if (m_syncing) {
            m_syncing = false;
            line.chop(1);
            out.partial = line.left(kMaxLineBytes);
            continue;
        }
        if (line.size() - 1 > kMaxLineBytes) {
            out.overlong << line.left(kMaxLineBytes);
            ++m_discarded;
            continue;
        }
        out.lines << line;
    }
    return out;
}

void LineFramer::reset(bool midStream)
{
    m_syncing = midStream;
    m_buffer.clear();
    m_discarding = false;
}
