#ifndef BUHO_CORE_VIEW_SERIESBUFFER_H
#define BUHO_CORE_VIEW_SERIESBUFFER_H

#include <QPointF>
#include <QVector>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>

// Historial de una gráfica con memoria acotada y reducción para dibujar
// (Etapa 5, REN-02; capa 3 «vista» de ADR-0004).
//
// Antes cada gráfica guardaba todos los puntos de la sesión en su QLineSeries,
// con animaciones, y los dibujaba todos: el coste crecía con la duración.
// Ahora:
//  - Los últimos `recentCapacity` puntos se guardan tal cual (resolución
//    completa; 65.536 son unos 22 min a 50 Hz).
//  - Toda la sesión se resume además en cubetas de `bucketSeconds`: de cada
//    una se guardan su mínimo y su máximo, dos muestras REALES (ningún valor
//    se inventa ni se promedia). Un pico sigue viéndose. Lo anterior a los
//    puntos recientes solo queda en ese resumen.
//  - Por encima de `coarseCapacity` cubetas (24 h de 1 s) se descarta lo más
//    antiguo y `truncated()` lo indica. Los datos completos están en
//    samples.csv; esto solo es lo que se dibuja.
//  - `visible()` devuelve a lo sumo `maxPoints` puntos de un intervalo: el
//    mínimo y el máximo de cada columna de píxeles, en orden de tiempo, y
//    siempre el último punto del intervalo. Si cada columna abarca una cubeta
//    o más, sale del resumen (coste según el número de cubetas, no de
//    muestras); si no, de las muestras.
//
// El tiempo no decrece (Timeline lo garantiza); un valor anterior al último se
// trata como si llegara en el mismo instante que el último.
class SeriesBuffer {
public:
    struct Point {
        double t = 0.0;
        double v = 0.0;
    };

    static constexpr std::size_t kDefaultRecent = 65536;
    static constexpr double kDefaultBucketSeconds = 1.0;
    static constexpr std::size_t kDefaultCoarse = 86400;

    explicit SeriesBuffer(std::size_t recentCapacity = kDefaultRecent,
                          double bucketSeconds = kDefaultBucketSeconds,
                          std::size_t coarseCapacity = kDefaultCoarse);

    void append(double t, double v);
    void clear();

    bool empty() const { return m_recent.empty() && m_coarse.empty(); }
    // Puntos guardados: los recientes más uno o dos por cubeta.
    std::size_t storedPoints() const;
    // Muestras recibidas desde el último clear() (incluidas las resumidas).
    std::uint64_t appended() const { return m_appended; }
    bool truncated() const { return m_truncated; }
    // Desde este instante hay resolución completa (el primer punto reciente).
    double fullResolutionFrom() const;
    double firstT() const;
    Point last() const;
    // Mínimo y máximo de todos los valores recibidos desde clear().
    double minValue() const { return m_min; }
    double maxValue() const { return m_max; }

    // Puntos de [t0, t1] reducidos a `maxPoints` como mucho (≥ 4).
    QVector<QPointF> visible(double t0, double t1, int maxPoints) const;
    // Punto guardado más cercano en tiempo a `t` (para el cursor).
    std::optional<Point> nearest(double t) const;

private:
    struct Bucket {
        std::int64_t index = 0;
        Point lo;   // mínimo de la cubeta
        Point hi;   // máximo de la cubeta
    };
    template <typename Fn> void forEachInRange(double t0, double t1, Fn&& fn) const;
    template <typename Fn> void forEachBucketInRange(double t0, double t1, Fn&& fn) const;
    void summarize(const Point& p);
    std::int64_t bucketOf(double t) const;
    std::int64_t firstRecentBucket() const;
    std::deque<Bucket>::const_iterator firstBucketFrom(double t0) const;

    std::size_t m_recentCapacity;
    double m_bucketSeconds;
    std::size_t m_coarseCapacity;
    std::deque<Bucket> m_coarse;   // resumen de toda la sesión
    std::deque<Point> m_recent;
    std::uint64_t m_appended = 0;
    bool m_truncated = false;
    double m_min = 0.0;
    double m_max = 0.0;
};

#endif // BUHO_CORE_VIEW_SERIESBUFFER_H
