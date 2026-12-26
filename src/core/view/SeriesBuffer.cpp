#include "core/view/SeriesBuffer.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// Los dos puntos de una cubeta en orden de tiempo (uno si coinciden).
template <typename Fn>
void emitBucket(const SeriesBuffer::Point& lo, const SeriesBuffer::Point& hi, double t0, double t1, Fn&& fn)
{
    const SeriesBuffer::Point& a = lo.t <= hi.t ? lo : hi;
    const SeriesBuffer::Point& b = lo.t <= hi.t ? hi : lo;
    if (a.t >= t0 && a.t <= t1)
        fn(a);
    const bool same = a.t == b.t && a.v == b.v;
    if (!same && b.t >= t0 && b.t <= t1)
        fn(b);
}

} // namespace

SeriesBuffer::SeriesBuffer(std::size_t recentCapacity, double bucketSeconds, std::size_t coarseCapacity)
    : m_recentCapacity(std::max<std::size_t>(recentCapacity, 1)),
      m_bucketSeconds(bucketSeconds > 0.0 ? bucketSeconds : kDefaultBucketSeconds),
      m_coarseCapacity(std::max<std::size_t>(coarseCapacity, 1))
{
}

std::int64_t SeriesBuffer::bucketOf(double t) const
{
    return std::int64_t(std::floor(t / m_bucketSeconds));
}

void SeriesBuffer::append(double t, double v)
{
    if (!empty())
        t = std::max(t, last().t);   // el tiempo no retrocede
    if (m_appended == 0) {
        m_min = m_max = v;
    } else {
        m_min = std::min(m_min, v);
        m_max = std::max(m_max, v);
    }
    ++m_appended;
    const Point p{t, v};
    m_recent.push_back(p);
    if (m_recent.size() > m_recentCapacity)
        m_recent.pop_front();
    summarize(p);
}

// Toda muestra entra en el resumen por cubetas (mínimo y máximo de cada una).
void SeriesBuffer::summarize(const Point& p)
{
    const std::int64_t index = bucketOf(p.t);
    if (!m_coarse.empty() && m_coarse.back().index == index) {
        Bucket& b = m_coarse.back();
        if (p.v < b.lo.v)
            b.lo = p;
        if (p.v > b.hi.v)
            b.hi = p;
        return;
    }
    m_coarse.push_back({index, p, p});
    if (m_coarse.size() > m_coarseCapacity) {
        m_coarse.pop_front();
        m_truncated = true;
    }
}

void SeriesBuffer::clear()
{
    m_coarse.clear();
    m_recent.clear();
    m_appended = 0;
    m_truncated = false;
    m_min = m_max = 0.0;
}

std::int64_t SeriesBuffer::firstRecentBucket() const
{
    return m_recent.empty() ? std::numeric_limits<std::int64_t>::max() : bucketOf(m_recent.front().t);
}

std::size_t SeriesBuffer::storedPoints() const
{
    // Las muestras recientes y, de lo anterior, los extremos de cada cubeta.
    std::size_t n = m_recent.size();
    const std::int64_t limit = firstRecentBucket();
    for (const Bucket& b : m_coarse) {
        if (b.index >= limit)
            break;
        n += (b.lo.t == b.hi.t && b.lo.v == b.hi.v) ? 1 : 2;
    }
    return n;
}

double SeriesBuffer::fullResolutionFrom() const
{
    return m_recent.empty() ? std::numeric_limits<double>::infinity() : m_recent.front().t;
}

double SeriesBuffer::firstT() const
{
    if (!m_coarse.empty())
        return std::min(m_coarse.front().lo.t, m_coarse.front().hi.t);
    return m_recent.empty() ? 0.0 : m_recent.front().t;
}

SeriesBuffer::Point SeriesBuffer::last() const
{
    if (!m_recent.empty())
        return m_recent.back();
    return {};
}

std::deque<SeriesBuffer::Bucket>::const_iterator SeriesBuffer::firstBucketFrom(double t0) const
{
    return std::lower_bound(m_coarse.begin(), m_coarse.end(), bucketOf(t0),
                            [](const Bucket& b, std::int64_t i) { return b.index < i; });
}

// Resolución completa: las cubetas anteriores a las muestras recientes y,
// después, las muestras recientes tal cual.
template <typename Fn>
void SeriesBuffer::forEachInRange(double t0, double t1, Fn&& fn) const
{
    if (!(t1 >= t0))
        return;
    const std::int64_t limit = firstRecentBucket();
    for (auto it = firstBucketFrom(t0); it != m_coarse.end() && it->index < limit
                                        && std::min(it->lo.t, it->hi.t) <= t1; ++it)
        emitBucket(it->lo, it->hi, t0, t1, fn);
    auto it = std::lower_bound(m_recent.begin(), m_recent.end(), t0,
                               [](const Point& p, double t) { return p.t < t; });
    for (; it != m_recent.end() && it->t <= t1; ++it)
        fn(*it);
}

// Solo el resumen: los extremos de cada cubeta del intervalo.
template <typename Fn>
void SeriesBuffer::forEachBucketInRange(double t0, double t1, Fn&& fn) const
{
    if (!(t1 >= t0))
        return;
    for (auto it = firstBucketFrom(t0); it != m_coarse.end() && std::min(it->lo.t, it->hi.t) <= t1; ++it)
        emitBucket(it->lo, it->hi, t0, t1, fn);
}

QVector<QPointF> SeriesBuffer::visible(double t0, double t1, int maxPoints) const
{
    QVector<QPointF> out;
    if (empty() || !(t1 >= t0))
        return out;
    maxPoints = std::max(maxPoints, 4);
    // Se reserva un punto para el último del intervalo.
    const int columns = std::max(1, (maxPoints - 1) / 2);
    const double width = (t1 - t0) / double(columns);

    // Columnas de 1 s o más (p. ej. «Máx» con una sesión larga): basta con el
    // resumen. El coste depende de las cubetas visibles, sin recorrer cada muestra.
    const bool fromSummary = width >= m_bucketSeconds;
    if (!fromSummary) {
        std::size_t count = 0;
        forEachInRange(t0, t1, [&count](const Point&) { ++count; });
        if (count <= std::size_t(maxPoints)) {
            out.reserve(int(count));
            forEachInRange(t0, t1, [&out](const Point& p) { out.append(QPointF(p.t, p.v)); });
            return out;
        }
    }

    // Mínimo y máximo por columna, en orden de tiempo.
    out.reserve(maxPoints);
    int column = -1;
    Point lo, hi, lastSeen;
    bool any = false;
    auto flush = [&] {
        if (column < 0)
            return;
        const Point& a = lo.t <= hi.t ? lo : hi;
        const Point& b = lo.t <= hi.t ? hi : lo;
        out.append(QPointF(a.t, a.v));
        if (!(a.t == b.t && a.v == b.v))
            out.append(QPointF(b.t, b.v));
    };
    auto add = [&](const Point& p) {
        const int c = width > 0.0 ? std::min(columns - 1, int((p.t - t0) / width)) : 0;
        if (c != column) {
            flush();
            column = c;
            lo = hi = p;
        } else {
            if (p.v < lo.v)
                lo = p;
            if (p.v > hi.v)
                hi = p;
        }
        lastSeen = p;
        any = true;
    };
    if (fromSummary)
        forEachBucketInRange(t0, t1, add);
    else
        forEachInRange(t0, t1, add);
    flush();
    // El último punto exacto del intervalo (el resumen solo tiene extremos).
    if (fromSummary && !m_recent.empty()) {
        auto it = std::upper_bound(m_recent.begin(), m_recent.end(), t1,
                                   [](double t, const Point& p) { return t < p.t; });
        if (it != m_recent.begin() && std::prev(it)->t >= t0)
            lastSeen = *std::prev(it), any = true;
    }
    if (any && (out.isEmpty() || out.constLast() != QPointF(lastSeen.t, lastSeen.v))) {
        if (!out.isEmpty() && out.constLast().x() > lastSeen.t)
            out.removeLast();   // nunca hacia atrás en el tiempo
        out.append(QPointF(lastSeen.t, lastSeen.v));
    }
    return out;
}

std::optional<SeriesBuffer::Point> SeriesBuffer::nearest(double t) const
{
    if (empty())
        return std::nullopt;
    std::optional<Point> best;
    auto consider = [&](const Point& p) {
        if (!best || std::abs(p.t - t) < std::abs(best->t - t))
            best = p;
    };
    if (!m_recent.empty() && t >= m_recent.front().t) {
        auto it = std::lower_bound(m_recent.begin(), m_recent.end(), t,
                                   [](const Point& p, double x) { return p.t < x; });
        if (it != m_recent.end())
            consider(*it);
        if (it != m_recent.begin())
            consider(*std::prev(it));
        return best;
    }
    if (!m_coarse.empty()) {
        auto it = firstBucketFrom(t);
        for (auto c : {it, it == m_coarse.begin() ? m_coarse.end() : std::prev(it)}) {
            if (c == m_coarse.end())
                continue;
            consider(c->lo);
            consider(c->hi);
        }
        if (it == m_coarse.end()) {
            consider(m_coarse.back().lo);
            consider(m_coarse.back().hi);
        }
    }
    if (!m_recent.empty())
        consider(m_recent.front());
    return best;
}
