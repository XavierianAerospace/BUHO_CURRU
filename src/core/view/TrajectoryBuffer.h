#ifndef BUHO_CORE_VIEW_TRAJECTORYBUFFER_H
#define BUHO_CORE_VIEW_TRAJECTORYBUFFER_H

#include <QVector>

#include <cstdint>

// Trayectoria de la vista 3D con memoria y coste acotados (Etapa 5, REN-03).
//
// Antes, con cada muestra se reconstruía la serie 3D entera: O(n) por muestra
// y O(n²) en la sesión. Ahora la vista añade solo lo nuevo y la trayectoria
// guarda a lo sumo `capacity` puntos: al llenarse se queda con uno de cada dos
// y desde ahí guarda uno de cada `stride()` (el recorrido entero sigue
// visible, con menos detalle en lo antiguo). Las últimas `trailSize` muestras
// se guardan siempre (la «estela» resaltada) y pasan a la trayectoria al salir.
class TrajectoryBuffer {
public:
    struct Point {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float t = 0.0f;   // segundos de la muestra (se muestra al seleccionar el punto)
    };
    enum class Change { None, Added, Compacted };

    explicit TrajectoryBuffer(int capacity = 20000, int trailSize = 2);

    // Añade una muestra. «Added»: la trayectoria ganó un punto al final;
    // «Compacted»: se rehízo entera (hay que volver a cargarla).
    Change push(const Point& p);
    void clear();

    const QVector<Point>& points() const { return m_points; }
    const QVector<Point>& trail() const { return m_trail; }
    int stride() const { return m_stride; }
    int capacity() const { return m_capacity; }
    std::uint64_t received() const { return m_received; }

private:
    int m_capacity;
    int m_trailSize;
    int m_stride = 1;
    std::uint64_t m_received = 0;
    std::uint64_t m_leaving = 0;   // muestras que han salido de la estela
    QVector<Point> m_points;
    QVector<Point> m_trail;
};

#endif // BUHO_CORE_VIEW_TRAJECTORYBUFFER_H
