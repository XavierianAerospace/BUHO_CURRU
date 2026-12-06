#ifndef BUHO_CORE_VIEW_ROCKETMESH_H
#define BUHO_CORE_VIEW_ROCKETMESH_H

#include <QByteArray>
#include <QVector>

#include <array>
#include <optional>

// Modelo CAD del cohete (assets/model/CoheteGUI.STL, el mismo del visor de
// ángulo de ataque) preparado para dibujarlo en la trayectoria 3D: con la PUNTA
// en el origen y el cuerpo hacia +Y hasta la COLA en y = 1 (longitud 1), para
// colocarlo con la punta en la última posición y orientarlo hacia la penúltima.
//
// El eje largo se toma de la caja que envuelve al modelo y la punta es el
// extremo más estrecho (en CoheteGUI.STL, x = 0 de 0 a 834,7 mm, con 13,6 mm de
// radio cerca de la punta y 70 mm en la cola).
class RocketMesh {
public:
    using Vertex = std::array<float, 3>;

    // STL binario o de texto. Vacío si no se puede leer o no tiene triángulos.
    static std::optional<RocketMesh> fromStl(const QByteArray& data);

    // Wavefront .obj (v, vt, vn, f v/vt/vn), el formato de Qt Data Visualization.
    QByteArray toObj() const;

    int triangleCount() const { return int(m_vertices.size() / 3); }
    const QVector<Vertex>& vertices() const { return m_vertices; }   // 3 por triángulo
    float radius() const { return m_radius; }   // radio máximo con longitud 1

private:
    QVector<Vertex> m_vertices;
    float m_radius = 0.0f;
};

#endif // BUHO_CORE_VIEW_ROCKETMESH_H
