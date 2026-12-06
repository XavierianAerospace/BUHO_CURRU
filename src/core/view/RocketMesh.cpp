#include "core/view/RocketMesh.h"

#include <QList>
#include <QString>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace {

using Vertex = RocketMesh::Vertex;

QVector<Vertex> readBinary(const QByteArray& data)
{
    QVector<Vertex> out;
    if (data.size() < 84)
        return out;
    quint32 n = 0;
    std::memcpy(&n, data.constData() + 80, 4);
    if (qint64(84) + qint64(n) * 50 != data.size())
        return out;
    out.reserve(int(n) * 3);
    for (quint32 i = 0; i < n; ++i) {
        const char* tri = data.constData() + 84 + qint64(i) * 50 + 12;   // sin la normal
        for (int k = 0; k < 3; ++k) {
            Vertex v;
            std::memcpy(v.data(), tri + 12 * k, 12);
            out.append(v);
        }
    }
    return out;
}

QVector<Vertex> readAscii(const QByteArray& data)
{
    QVector<Vertex> out;
    for (const QByteArray& raw : data.split('\n')) {
        const QList<QByteArray> parts = raw.simplified().split(' ');
        if (parts.size() == 4 && parts[0] == "vertex") {
            bool a = false, b = false, c = false;
            const Vertex v{parts[1].toFloat(&a), parts[2].toFloat(&b), parts[3].toFloat(&c)};
            if (!(a && b && c))
                return {};
            out.append(v);
        }
    }
    if (out.size() % 3 != 0)
        return {};
    return out;
}

} // namespace

std::optional<RocketMesh> RocketMesh::fromStl(const QByteArray& data)
{
    QVector<Vertex> v = readBinary(data);
    if (v.isEmpty())
        v = readAscii(data);
    if (v.isEmpty())
        return std::nullopt;

    Vertex lo{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Vertex hi{-lo[0], -lo[1], -lo[2]};
    for (const Vertex& p : v)
        for (int a = 0; a < 3; ++a) {
            lo[a] = std::min(lo[a], p[a]);
            hi[a] = std::max(hi[a], p[a]);
        }
    int axis = 0;
    for (int a = 1; a < 3; ++a)
        if (hi[a] - lo[a] > hi[axis] - lo[axis])
            axis = a;
    const float length = hi[axis] - lo[axis];
    if (!(length > 0.0f))
        return std::nullopt;
    const int u = (axis + 1) % 3;
    const int w = (axis + 2) % 3;
    const float cu = (lo[u] + hi[u]) / 2.0f;
    const float cw = (lo[w] + hi[w]) / 2.0f;

    // La punta es el extremo más estrecho (radio máximo en el 10 % de cada extremo).
    float rLo = 0.0f, rHi = 0.0f;
    for (const Vertex& p : v) {
        const float r = std::hypot(p[u] - cu, p[w] - cw);
        if (p[axis] <= lo[axis] + 0.1f * length) rLo = std::max(rLo, r);
        if (p[axis] >= hi[axis] - 0.1f * length) rHi = std::max(rHi, r);
    }
    const bool noseAtLow = rLo <= rHi;

    // Punta en el origen, cola en y = 1. (w, eje, u) -> (x, y, z) es una
    // permutación cíclica (no refleja); si además se invierte el eje (punta en
    // el máximo), sí hay reflexión y se invierte el orden de los vértices para
    // que las caras sigan mirando hacia fuera.
    RocketMesh mesh;
    mesh.m_vertices.reserve(v.size());
    float radius = 0.0f;
    for (const Vertex& p : v) {
        const float y = noseAtLow ? (p[axis] - lo[axis]) / length : (hi[axis] - p[axis]) / length;
        const float x = (p[w] - cw) / length;   // (w, eje, u) -> (x, y, z): permutación cíclica
        const float z = (p[u] - cu) / length;
        radius = std::max(radius, std::hypot(x, z));
        mesh.m_vertices.append({x, y, z});
    }
    if (!noseAtLow)
        for (int i = 0; i + 2 < mesh.m_vertices.size(); i += 3)
            std::swap(mesh.m_vertices[i + 1], mesh.m_vertices[i + 2]);
    mesh.m_radius = radius;
    return mesh;
}

QByteArray RocketMesh::toObj() const
{
    QByteArray out;
    out.reserve(m_vertices.size() * 40);
    out += "# CoheteGUI: punta en el origen, cola en y = 1\n";
    for (const Vertex& p : m_vertices)
        out += "v " + QByteArray::number(p[0], 'g', 7) + ' ' + QByteArray::number(p[1], 'g', 7) + ' '
               + QByteArray::number(p[2], 'g', 7) + '\n';
    out += "vt 0 0\n";
    for (int i = 0; i + 2 < m_vertices.size(); i += 3) {
        const Vertex& a = m_vertices[i];
        const Vertex& b = m_vertices[i + 1];
        const Vertex& c = m_vertices[i + 2];
        const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
        const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
        float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (len > 0.0f) { nx /= len; ny /= len; nz /= len; }
        out += "vn " + QByteArray::number(nx, 'g', 6) + ' ' + QByteArray::number(ny, 'g', 6) + ' '
               + QByteArray::number(nz, 'g', 6) + '\n';
    }
    for (int t = 0; t < triangleCount(); ++t) {
        const QByteArray n = QByteArray::number(t + 1);
        out += "f " + QByteArray::number(3 * t + 1) + "/1/" + n + ' ' + QByteArray::number(3 * t + 2) + "/1/" + n
               + ' ' + QByteArray::number(3 * t + 3) + "/1/" + n + '\n';
    }
    return out;
}
