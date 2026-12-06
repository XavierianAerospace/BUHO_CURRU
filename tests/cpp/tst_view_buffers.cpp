// Búferes de la vista (Etapa 5; REN-02, REN-03): memoria acotada, reducción
// para dibujar que conserva los extremos reales y trayectoria 3D incremental.
#include "core/view/SeriesBuffer.h"
#include "core/view/TrajectoryBuffer.h"
#include "core/view/LocalTangentPlane.h"
#include "core/view/RocketMesh.h"

#include <QElapsedTimer>
#include <QSet>
#include <QFile>
#include <QtTest>

#include <array>
#include <cmath>

namespace {

// Señal de prueba: senoide con un pico aislado en la muestra `spikeAt`.
double signal(int i, int spikeAt)
{
    return i == spikeAt ? 1000.0 : 10.0 * std::sin(i / 50.0);
}

bool sortedByTime(const QVector<QPointF>& pts)
{
    for (int i = 1; i < pts.size(); ++i)
        if (pts[i].x() < pts[i - 1].x())
            return false;
    return true;
}

} // namespace

class TestViewBuffers : public QObject
{
    Q_OBJECT

private slots:
    // Con pocos puntos se dibujan todos, tal cual.
    void fewPointsAreDrawnAsTheyAre()
    {
        SeriesBuffer b;
        for (int i = 0; i < 10; ++i)
            b.append(i * 0.2, i * 1.5);
        const QVector<QPointF> v = b.visible(0.0, 10.0, 100);
        QCOMPARE(v.size(), 10);
        for (int i = 0; i < 10; ++i)
            QCOMPARE(v[i], QPointF(i * 0.2, i * 1.5));
        QCOMPARE(b.storedPoints(), std::size_t(10));
        QCOMPARE(b.appended(), quint64(10));
        QCOMPARE(b.last().v, 13.5);
    }

    // La memoria no crece con la duración: recientes + 2 por cubeta, y lo más
    // antiguo se descarta avisando.
    void memoryIsBounded()
    {
        SeriesBuffer b(100, 1.0, 50);
        for (int i = 0; i < 10000; ++i)   // 1000 s a 10 Hz
            b.append(i * 0.1, signal(i, -1));
        QVERIFY(b.storedPoints() <= 100 + 2 * 50);
        QVERIFY(b.truncated());
        QCOMPARE(b.appended(), quint64(10000));
        QVERIFY(b.firstT() >= 1000.0 - 10.0 - 51.0);   // 100 recientes (10 s) + 50 cubetas de 1 s
        QVERIFY(qAbs(b.fullResolutionFrom() - 990.0) < 1e-6);
        b.clear();
        QVERIFY(b.empty());
        QVERIFY(!b.truncated());
        QCOMPARE(b.storedPoints(), std::size_t(0));
    }

    // Lo resumido son muestras reales: el mínimo y el máximo de cada segundo.
    // Un pico antiguo sigue en la gráfica.
    void foldedHistoryKeepsRealExtremes()
    {
        SeriesBuffer b(500, 1.0, 100000);
        QSet<QPair<double, double>> input;
        const int spikeAt = 1234;
        for (int i = 0; i < 20000; ++i) {   // 400 s a 50 Hz
            const double t = i * 0.02;
            const double v = signal(i, spikeAt);
            b.append(t, v);
            input.insert({t, v});
        }
        const QVector<QPointF> all = b.visible(0.0, 400.0, 1000000);
        QVERIFY(sortedByTime(all));
        for (const QPointF& p : all)
            QVERIFY2(input.contains({p.x(), p.y()}), "un punto que no se recibió");
        bool spike = false;
        for (const QPointF& p : all)
            spike = spike || p.y() == 1000.0;
        QVERIFY(spike);
        QCOMPARE(b.maxValue(), 1000.0);
        // Cada segundo antiguo conserva su mínimo y su máximo exactos.
        for (int second = 0; second < 380; second += 37) {
            double lo = 1e9, hi = -1e9;
            for (int i = std::max(0, second * 50 - 2); i < (second + 1) * 50 + 2; ++i) {
                if (std::floor(i * 0.02) != second)
                    continue;   // la misma cubeta que el búfer, también en los bordes
                lo = std::min(lo, signal(i, spikeAt));
                hi = std::max(hi, signal(i, spikeAt));
            }
            double seenLo = 1e9, seenHi = -1e9;
            for (const QPointF& p : all)
                if (std::floor(p.x()) == second) {
                    seenLo = std::min(seenLo, p.y());
                    seenHi = std::max(seenHi, p.y());
                }
            QCOMPARE(seenLo, lo);
            QCOMPARE(seenHi, hi);
        }
    }

    // Reducción a un ancho de pantalla: a lo sumo maxPoints, en orden, dentro
    // del intervalo, con el pico, los extremos y el último punto.
    void reductionKeepsShapeSpikeAndLastPoint_data()
    {
        QTest::addColumn<double>("t0");
        QTest::addColumn<double>("t1");
        QTest::addColumn<int>("maxPoints");
        QTest::newRow("todo, 400 px") << 0.0 << 2000.0 << 800;
        QTest::newRow("60 s, 1000 px") << 1940.0 << 2000.0 << 2000;
        QTest::newRow("tramo antiguo") << 10.0 << 50.0 << 100;
        QTest::newRow("mínimo") << 0.0 << 2000.0 << 1;
    }
    void reductionKeepsShapeSpikeAndLastPoint()
    {
        QFETCH(double, t0);
        QFETCH(double, t1);
        QFETCH(int, maxPoints);
        SeriesBuffer b;   // valores por defecto: 65.536 recientes
        const int n = 100000;   // 2000 s a 50 Hz: 34.464 se resumen
        for (int i = 0; i < n; ++i) {
            const double v = (i == 1234 || i == n - 1500) ? 1000.0 : 10.0 * std::sin(i / 50.0);
            b.append(i * 0.02, v);
        }
        const QVector<QPointF> v = b.visible(t0, t1, maxPoints);
        QVERIFY(!v.isEmpty());
        QVERIFY2(v.size() <= std::max(maxPoints, 4), qPrintable(QString::number(v.size())));
        QVERIFY(sortedByTime(v));
        for (const QPointF& p : v)
            QVERIFY(p.x() >= t0 && p.x() <= t1);
        // El último punto del intervalo siempre está.
        QPointF lastIn;
        for (int i = n - 1; i >= 0; --i)
            if (i * 0.02 <= t1) {
                lastIn = QPointF(i * 0.02, (i == 1234 || i == n - 1500) ? 1000.0 : 10.0 * std::sin(i / 50.0));
                break;
            }
        if (maxPoints >= 4 && t1 >= b.fullResolutionFrom())   // en lo resumido, el último guardado
            QCOMPARE(v.constLast(), lastIn);
        // Un pico dentro del intervalo no desaparece.
        for (int spike : {1234, n - 1500}) {
            if (spike * 0.02 < t0 || spike * 0.02 > t1 || maxPoints < 4)
                continue;
            bool found = false;
            for (const QPointF& p : v)
                found = found || p.y() == 1000.0;
            QVERIFY2(found, "el pico desapareció al reducir");
        }
    }

    // El cursor busca el punto guardado más cercano.
    void nearestPoint()
    {
        SeriesBuffer b(100, 1.0, 1000);
        QVERIFY(!b.nearest(1.0).has_value());
        for (int i = 0; i < 1000; ++i)   // 100 s a 10 Hz; resolución completa desde 90 s
            b.append(i * 0.1, i);
        const auto recent = b.nearest(95.04);
        QVERIFY(recent);
        QVERIFY(qAbs(recent->t - 95.0) < 1e-6);
        QCOMPARE(recent->v, 950.0);
        // En lo resumido: el extremo más cercano de las cubetas vecinas.
        const auto old = b.nearest(10.45);
        QVERIFY(old);
        QVERIFY(qAbs(old->t - 10.0) < 1e-6 || qAbs(old->t - 10.9) < 1e-6);
        QVERIFY(qAbs(b.nearest(-5.0)->t - 0.0) < 1e-6);
        QVERIFY(qAbs(b.nearest(500.0)->t - 99.9) < 1e-6);
    }

    // El tiempo no retrocede (Timeline lo garantiza; aquí se protege igual).
    void timeNeverGoesBack()
    {
        SeriesBuffer b;
        b.append(5.0, 1.0);
        b.append(3.0, 2.0);
        QCOMPARE(b.last().t, 5.0);
        QVERIFY(sortedByTime(b.visible(0.0, 10.0, 100)));
    }

    // Coste de preparar lo que se dibuja con 2 h a 50 Hz (ventana «Máx», 1.000 px).
    void reductionCostWithTwoHours()
    {
        SeriesBuffer b;
        const int n = 2 * 3600 * 50;
        for (int i = 0; i < n; ++i)
            b.append(i * 0.02, 10.0 * std::sin(i / 50.0));
        QVERIFY(b.storedPoints() < 65536 + 2 * 7200 + 1);
        QElapsedTimer t;
        t.start();
        int total = 0;
        for (int r = 0; r < 20; ++r)
            total += b.visible(0.0, n * 0.02, 2000).size();
        const double ms = t.nsecsElapsed() / 1e6 / 20.0;
        qInfo("2 h a 50 Hz: %zu puntos guardados; reducir a 2.000 puntos: %.2f ms por gráfica", b.storedPoints(), ms);
        QVERIFY(total > 0);
    }

    // Trayectoria 3D: la estela guarda las dos últimas; el resto, en orden.
    void trajectoryKeepsTrailAndHistory()
    {
        TrajectoryBuffer tr(100, 2);
        QCOMPARE(tr.push({0, 0, 0}), TrajectoryBuffer::Change::None);
        QCOMPARE(tr.push({1, 0, 0}), TrajectoryBuffer::Change::None);
        QCOMPARE(tr.push({2, 0, 0}), TrajectoryBuffer::Change::Added);
        QCOMPARE(tr.points().size(), 1);
        QCOMPARE(tr.points()[0].x, 0.0f);
        QCOMPARE(tr.trail().size(), 2);
        QCOMPARE(tr.trail()[1].x, 2.0f);
        for (int i = 3; i < 50; ++i)
            QCOMPARE(tr.push({float(i), 0, 0}), TrajectoryBuffer::Change::Added);
        QCOMPARE(tr.points().size(), 48);
        for (int i = 0; i < 48; ++i)
            QCOMPARE(tr.points()[i].x, float(i));
        tr.clear();
        QVERIFY(tr.points().isEmpty() && tr.trail().isEmpty());
        QCOMPARE(tr.stride(), 1);
    }

    // Al llenarse se queda con uno de cada dos, uniforme en toda la sesión, y
    // el número de recargas completas es logarítmico.
    void trajectoryIsBoundedAndUniform()
    {
        TrajectoryBuffer tr(64, 2);
        int compactions = 0;
        const int n = 100000;
        for (int i = 0; i < n; ++i)
            compactions += tr.push({float(i), 0, 0}) == TrajectoryBuffer::Change::Compacted ? 1 : 0;
        QVERIFY(tr.points().size() <= 64);
        QVERIFY(tr.points().size() > 32);
        QCOMPARE(tr.stride() & (tr.stride() - 1), 0);   // potencia de dos
        for (int i = 0; i < tr.points().size(); ++i)
            QCOMPARE(tr.points()[i].x, float(i * tr.stride()));
        QCOMPARE(tr.trail().constLast().x, float(n - 1));
        QVERIFY(compactions <= 12);
        QCOMPARE(tr.received(), quint64(n));
    }
    // Trayectoria en metros (Documento 8 §5.3): el origen es (0, 0, 0) y una
    // milésima de grado mide lo que mide sobre WGS-84 en Bogotá, a 2600 m.
    void localTangentPlaneGivesMetresFromTheOrigin()
    {
        const LocalTangentPlane ltp(4.65, -74.1, 2600.0);
        const LocalTangentPlane::Enu o = ltp.toEnu(4.65, -74.1, 2600.0);
        QVERIFY(std::abs(o.east) < 1e-6 && std::abs(o.north) < 1e-6 && std::abs(o.up) < 1e-6);

        // 0,001° de longitud a 4,65° de latitud: (N(φ) + h)·cos(φ)·Δλ = 111,00 m hacia el este.
        const LocalTangentPlane::Enu e = ltp.toEnu(4.65, -74.099, 2600.0);
        QVERIFY2(std::abs(e.east - 111.00) < 0.02, qPrintable(QString::number(e.east, 'f', 4)));
        QVERIFY(std::abs(e.north) < 0.01);

        // 0,001° de latitud: (M(φ) + h)·Δφ = 110,63 m hacia el norte;
        // hacia el sur, lo mismo con signo contrario.
        const LocalTangentPlane::Enu n = ltp.toEnu(4.651, -74.1, 2600.0);
        const LocalTangentPlane::Enu s = ltp.toEnu(4.649, -74.1, 2600.0);
        QVERIFY2(std::abs(n.north - 110.63) < 0.02, qPrintable(QString::number(n.north, 'f', 4)));
        QVERIFY(std::abs(n.east) < 0.01);
        QVERIFY(std::abs(n.north + s.north) < 0.01);

        // El plano es tangente: a 10 km sobre el elipsoide la Tierra «cae» d²/2R ≈ 7,8 m.
        const LocalTangentPlane::Enu far = ltp.toEnu(4.65, -74.1 + 10000.0 / 110950.0, 2600.0);
        QVERIFY2(std::abs(far.up + 7.8) < 0.2, qPrintable(QString::number(far.up, 'f', 3)));
    }

    // Lo inverso (para rotular en grados): ida y vuelta al milímetro.
    void localTangentPlaneRoundTrip()
    {
        const LocalTangentPlane ltp(4.65, -74.1, 2600.0);
        for (const auto& p : {std::array<double, 3>{4.651, -74.099, 2700.0}, std::array<double, 3>{4.0, -75.0, 2600.0}}) {
            const LocalTangentPlane::Enu e = ltp.toEnu(p[0], p[1], p[2]);
            const LocalTangentPlane::Geodetic g = ltp.toGeodetic(e.east, e.north, e.up);
            QVERIFY(std::abs(g.latitude - p[0]) < 1e-8);    // ~1 mm
            QVERIFY(std::abs(g.longitude - p[1]) < 1e-8);
            QVERIFY(std::abs(g.height - p[2]) < 1e-3);
        }
    }

    // El modelo del cohete (el STL del visor): punta en el origen, cola en y = 1
    // y la punta en el extremo estrecho.
    void rocketMeshFromTheCadModel()
    {
        QFile f(QStringLiteral(BUHO_SOURCE_ROOT "/assets/model/CoheteGUI.STL"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const std::optional<RocketMesh> mesh = RocketMesh::fromStl(f.readAll());
        QVERIFY(mesh.has_value());
        QCOMPARE(mesh->triangleCount(), 8060);
        float yMin = 1e9f, yMax = -1e9f, rNose = 0.0f, rTail = 0.0f;
        for (const RocketMesh::Vertex& v : mesh->vertices()) {
            yMin = std::min(yMin, v[1]);
            yMax = std::max(yMax, v[1]);
            const float r = std::hypot(v[0], v[2]);
            if (v[1] < 0.1f) rNose = std::max(rNose, r);
            if (v[1] > 0.9f) rTail = std::max(rTail, r);
        }
        QVERIFY(std::abs(yMin) < 1e-6f);
        QVERIFY(std::abs(yMax - 1.0f) < 1e-6f);
        QVERIFY2(rNose < rTail / 2.0f, qPrintable(QString("%1 %2").arg(rNose).arg(rTail)));
        QVERIFY(std::abs(mesh->radius() - 70.0f / 834.7f) < 1e-3f);   // 140 mm de diámetro, 834,7 mm de largo
        const QByteArray obj = mesh->toObj();
        QCOMPARE(obj.count("\nf "), 8060);
        QCOMPARE(obj.count("\nvn "), 8060);

        // STL de texto, y datos que no son STL.
        const QByteArray ascii = "solid t\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 10 0 0\nvertex 0 1 0\n"
                                 "endloop\nendfacet\nendsolid t\n";
        QCOMPARE(RocketMesh::fromStl(ascii)->triangleCount(), 1);
        QVERIFY(!RocketMesh::fromStl("no es un STL").has_value());
    }

    // Misma escala en Este y Norte, centrada en los datos y con un ancho mínimo.
    void horizontalAxesShareTheSameScale()
    {
        const HorizontalRanges r = equalScaleRanges(-50.0, 150.0, 10.0, 30.0);
        QCOMPARE(r.eastMax - r.eastMin, r.northMax - r.northMin);
        QCOMPARE(r.eastMin, -50.0f);
        QCOMPARE(r.eastMax, 150.0f);
        QCOMPARE(r.northMin, -80.0f);   // 200 m de ancho, centrado en 20 m
        QCOMPARE(r.northMax, 120.0f);

        const HorizontalRanges still = equalScaleRanges(5.0, 5.0, -2.0, -2.0, 10.0);
        QCOMPARE(still.eastMin, 0.0f);
        QCOMPARE(still.eastMax, 10.0f);
        QCOMPARE(still.northMin, -7.0f);
        QCOMPARE(still.northMax, 3.0f);
    }
};

QTEST_GUILESS_MAIN(TestViewBuffers)
#include "tst_view_buffers.moc"
