#include "core/view/TrajectoryBuffer.h"

#include <algorithm>

TrajectoryBuffer::TrajectoryBuffer(int capacity, int trailSize)
    : m_capacity(std::max(capacity, 2)), m_trailSize(std::max(trailSize, 1))
{
    m_points.reserve(m_capacity + 1);
}

TrajectoryBuffer::Change TrajectoryBuffer::push(const Point& p)
{
    ++m_received;
    m_trail.append(p);
    if (m_trail.size() <= m_trailSize)
        return Change::None;
    const Point leaving = m_trail.takeFirst();
    const bool keep = m_leaving % std::uint64_t(m_stride) == 0;
    ++m_leaving;
    if (!keep)
        return Change::None;
    m_points.append(leaving);
    if (m_points.size() <= m_capacity)
        return Change::Added;
    // Lleno: uno de cada dos, y desde ahora uno de cada 2·stride.
    int w = 0;
    for (int r = 0; r < m_points.size(); r += 2)
        m_points[w++] = m_points[r];
    m_points.resize(w);
    m_stride *= 2;
    return Change::Compacted;
}

void TrajectoryBuffer::clear()
{
    m_points.clear();
    m_trail.clear();
    m_stride = 1;
    m_received = 0;
    m_leaving = 0;
}
