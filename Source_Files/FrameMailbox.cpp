#include "FrameMailbox.h"

#include <QMutexLocker>

bool FrameMailbox::put(const QImage& frame)
{
    QMutexLocker lock(&m_mutex);
    ++m_stats.offered;
    const bool wasEmpty = !m_full;
    if (m_full)
        ++m_stats.dropped;   // la interfaz no llegó a ver el anterior
    m_frame = frame;
    m_full = true;
    return wasEmpty;
}

bool FrameMailbox::take(QImage* frame)
{
    QMutexLocker lock(&m_mutex);
    if (!m_full)
        return false;
    *frame = std::move(m_frame);
    m_frame = QImage();
    m_full = false;
    ++m_stats.delivered;
    return true;
}

FrameMailbox::Stats FrameMailbox::stats() const
{
    QMutexLocker lock(&m_mutex);
    return m_stats;
}

bool FrameMailbox::pending() const
{
    QMutexLocker lock(&m_mutex);
    return m_full;
}
