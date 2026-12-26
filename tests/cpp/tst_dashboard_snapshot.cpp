// Golden master de la ventana 2D (Etapa 2, COD-01).
//
// Fija lo que la ventana 2D muestra antes de dividirla en ChartPanel +
// DashboardViewModel: series y puntos de cada gráfica, ejes, nivel de alerta,
// seguimiento automático, tarjetas (título = valor), textos sueltos y el
// overlay del ratón, a lo largo de una secuencia fija: muestras válidas, un
// dato inválido, una trama sin presión, una alerta, la ventana de tiempo, el
// hover, el modo archivo y "Reiniciar".
//
// La referencia (tests/fixtures/dashboard_snapshot.txt) se generó con el código
// anterior a la división (BUHO_RECORD_SNAPSHOT=1). La hora y la fecha locales y
// la tasa de tramas se normalizan porque dependen del reloj.
//
// Regrabada a propósito en la Etapa 3: al entrar en modo archivo las gráficas se
// vacían (REN-06) y el eje X está en segundos (DAT-13). Para que el eje sea
// reproducible, las tramas pasan por el mismo camino que en la adquisición
// (parser y reglas de calidad: validateLine) con tiempos de recepción fijos a
// 5 Hz, el ritmo del simulador, y se publican en el bus.
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "SensorManager.h"
#include "WindowManager.h"
#include "widget.h"
#include "AlertBanner.h"
#include "ChartPanel.h"
#include "core/quality/SamplePipeline.h"

#include <QFile>
#include <QFrame>
#include <QGraphicsTextItem>
#include <QLabel>
#include <QMouseEvent>
#include <QSlider>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <QtTest>

#include <algorithm>

using namespace buho_test;

namespace {

const QString kFixture = QStringLiteral(BUHO_FIXTURES_DIR "/dashboard_snapshot.txt");

QString number(double v)
{
    return QString::number(v, 'g', 10);
}

HoverChartView* viewFor(const QWidget& root, const QString& seriesName)
{
    const auto views = root.findChildren<HoverChartView*>();
    for (HoverChartView* v : views)
        for (QAbstractSeries* s : v->chart()->series())
            if (s->objectName() == seriesName)
                return v;
    return nullptr;
}

QString dumpCharts(const QWidget& root)
{
    QStringList out;
    const auto views = root.findChildren<HoverChartView*>();
    for (HoverChartView* v : views) {
        auto* s = qobject_cast<QLineSeries*>(v->chart()->series().value(0));
        if (!s)
            continue;
        QStringList points;
        for (const QPointF& p : s->points())
            points << "(" + number(p.x()) + "," + number(p.y()) + ")";
        auto* panel = qobject_cast<ChartPanel*>(v);
        QStringList axes;
        for (Qt::Orientation o : {Qt::Horizontal, Qt::Vertical}) {
            const auto list = v->chart()->axes(o);
            auto* ax = list.isEmpty() ? nullptr : qobject_cast<QValueAxis*>(list.first());
            // El título completo: el que se ve depende de la fuente y del tamaño.
            axes << (ax ? "[" + number(ax->min()) + "," + number(ax->max()) + "] \"" +
                              (panel ? panel->axisTitle(o) : ax->titleText()) + "\""
                        : "-");
        }
        out << QString("grafica %1: nombre=\"%2\" color=%3 puntos=%4 ejeX=%5 ejeY=%6 alerta=%7 insignia=\"%8\" sigue=%9")
                   .arg(s->objectName(), s->name(), s->color().name(), points.join(""), axes[0], axes[1])
                   .arg(v->alertLevel())
                   .arg(panel ? panel->alertBadgeText() : QString())
                   .arg(v->autoFollow() ? "si" : "no");
    }
    out.sort();
    return out.join('\n');
}

QString normalizedValue(const QString& title, const QString& value)
{
    if (value == QStringLiteral("—"))
        return value;
    if (title == "Fecha local" || title == "Hora local" || title == "Inicio sesión")
        return "<reloj>";
    if (title == "Frecuencia")
        return "<tasa>";
    return value;
}

// Tarjetas: un QFrame con exactamente dos etiquetas (título y valor).
QString dumpCards(const QWidget& root)
{
    QStringList out;
    const auto frames = root.findChildren<QFrame*>();
    for (const QFrame* f : frames) {
        if (qobject_cast<const QLabel*>(f) || f->property("role").toString() == "banner")
            continue;   // la franja de avisos se vuelca aparte
        const auto labels = f->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly);
        if (labels.size() != 2)
            continue;
        const QString title = labels[0]->text();
        out << QString("tarjeta \"%1\" = \"%2\" tooltip=\"%3\"")
                   .arg(title, normalizedValue(title, labels[1]->text()), labels[1]->toolTip());
    }
    out.sort();
    return out.join('\n');
}

// Etiquetas que no son de ninguna tarjeta.
QString dumpLooseLabels(const QWidget& root)
{
    QStringList out;
    const auto labels = root.findChildren<QLabel*>();
    for (const QLabel* l : labels) {
        const auto* card = qobject_cast<const QFrame*>(l->parentWidget());
        if (card && card->property("role").toString() == "banner")
            continue;
        if (card && !qobject_cast<const QLabel*>(card)
            && card->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly).size() == 2)
            continue;
        out << "etiqueta \"" + l->text() + "\"";
    }
    out.sort();
    return out.join('\n');
}

QString dumpOverlay(const QWidget& root)
{
    QStringList out;
    const auto views = root.findChildren<HoverChartView*>();
    for (HoverChartView* v : views) {
        if (!v->scene())
            continue;
        for (QGraphicsItem* item : v->scene()->items())
            if (auto* t = dynamic_cast<QGraphicsTextItem*>(item))
                if (t->toPlainText().startsWith("t: "))
                    out << "overlay " + v->chart()->series().value(0)->objectName() + " \"" +
                               t->toPlainText().replace('\n', " | ") + "\"";
    }
    out.sort();
    return out.join('\n');
}

QString dump(const QString& step, const Widget& w)
{
    QStringList parts{"== " + step, "titulo \"" + w.windowTitle() + "\"", dumpCharts(w), dumpCards(w),
                      dumpLooseLabels(w)};
    const QString overlay = dumpOverlay(w);
    if (!overlay.isEmpty())
        parts << overlay;
    for (const AlertBanner* banner : w.findChildren<AlertBanner*>())
        if (!banner->text().isEmpty())
            parts << "aviso \"" + banner->text() + "\"";
    return parts.join('\n');
}

// Tramas -> muestras validadas con tiempos de recepción a 5 Hz.
class FrameFeeder
{
public:
    explicit FrameFeeder(TelemetryBus* bus) : m_bus(bus) {}
    void feed(QByteArray frame)
    {
        if (frame.endsWith('\n'))
            frame.chop(1);
        SensorData s;
        s.seq = ++m_seq;
        s.rxMonoNs = int64_t(m_seq - 1) * 200000000;
        s.rxUtcMs = 1795000000000 + int64_t(m_seq - 1) * 200;
        if (validateLine(frame, s, m_cleaner).accepted())
            m_bus->publish(s);
    }
    // "Reiniciar": sesión nueva.
    void restart()
    {
        m_seq = 0;
        m_cleaner.reset();
    }

private:
    TelemetryBus* m_bus;
    DataCleaner m_cleaner;
    uint64_t m_seq = 0;
};

QByteArray frameWith(const QList<QPair<int, QByteArray>>& replacements, int fields = 17)
{
    QList<QByteArray> parts = frame17().split(',');
    for (const auto& r : replacements)
        parts[r.first] = r.second;
    return parts.mid(0, fields).join(',') + "\n";
}

void hover(HoverChartView* view, const QPointF& value)
{
    auto* series = qobject_cast<QLineSeries*>(view->chart()->series().value(0));
    const QPointF scene = view->chart()->mapToPosition(value, series);
    const QPoint pos = view->mapFromScene(scene);
    QMouseEvent move(QEvent::MouseMove, QPointF(pos), QPointF(view->viewport()->mapToGlobal(pos)),
                     Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &move);
}

} // namespace

class TestDashboardSnapshot : public QObject
{
    Q_OBJECT

private slots:
    void init() { resetProbes(); }

    void dashboardBehaviourIsUnchanged()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        SensorManager manager(&bus);
        // El puerto por defecto es COM3 en Windows y /dev/pts/3 en Linux: se fija para
        // que la referencia sea la misma en los dos (CI de Linux, TC-REG-02).
        manager.setSerialDefaults(QStringLiteral("COM3"), 115200);
        WindowManager windows;
        windows.setSensorManager(&manager);
        Widget dashboard(&windows);
        dashboard.resize(1280, 720);
        dashboard.show();
        QTest::qWait(50);

        FrameFeeder feeder(&bus);
        QStringList steps;
        steps << dump("inicial", dashboard);

        // 10 muestras. Latitud inválida en la 2.ª; la 3.ª sin presión ni
        // temperatura (15 campos); la última con avisos (Roll 31, satélites 4,
        // presión 752 con los límites por defecto) y un crítico (yaw 70).
        QList<QByteArray> frames = {
            frameWith({}),
            frameWith({{0, "95.5"}, {7, "2.50"}}),
            frameWith({{7, "3.50"}}, 15),
            frameWith({{7, "2.00"}, {15, "1013.25"}}),
        };
        for (int i = 0; i < 5; ++i)
            frames << frameWith({{7, QByteArray::number(5 + i) + ".00"}, {15, "1013.25"}, {14, QByteArray::number(100 + 10 * i) + ".00"}});
        frames << frameWith({{7, "31.00"}, {9, "70.00"}, {5, "4"}});
        for (const QByteArray& f : std::as_const(frames))
            feeder.feed(f);
        auto* roll = qobject_cast<QLineSeries*>(viewFor(dashboard, "Roll")->chart()->series().value(0));
        QTRY_COMPARE(roll->count(), 10);   // las muestras llegan encoladas a la ventana
        steps << dump("diez muestras", dashboard);

        QSlider* slider = dashboard.findChild<QSlider*>();
        QVERIFY(slider);
        slider->setValue(0);   // ventana de 5 s
        steps << dump("ventana 5 s", dashboard);
        slider->setValue(7);   // máx
        steps << dump("ventana max", dashboard);

        hover(viewFor(dashboard, "Roll"), QPointF(1, 2.5));
        steps << dump("hover Roll t=1", dashboard);
        hover(viewFor(dashboard, "AltDiff"), QPointF(1.2, 120));   // 7.ª muestra: t = 1,2 s a 5 Hz
        steps << dump("hover AltDiff t=1.2", dashboard);

        windows.setModoArchivo(true, "sesion.csv");
        steps << dump("modo archivo", dashboard);
        windows.setModoArchivo(false);
        steps << dump("fin modo archivo", dashboard);

        windows.requestReset();
        QTest::qWait(50);
        steps << dump("reiniciar", dashboard);
        feeder.restart();
        feeder.feed(frameWith({{7, "4.00"}}));
        QTRY_COMPARE(roll->count(), 1);
        steps << dump("muestra tras reiniciar", dashboard);
        manager.shutdown();

        const QString actual = steps.join("\n\n") + "\n";
        if (qEnvironmentVariable("BUHO_RECORD_SNAPSHOT") == "1") {
            QFile out(kFixture);
            QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
            out.write(actual.toUtf8());
            QSKIP("Referencia grabada en tests/fixtures/dashboard_snapshot.txt");
        }
        QFile in(kFixture);
        QVERIFY2(in.open(QIODevice::ReadOnly), "falta la referencia: grabar con BUHO_RECORD_SNAPSHOT=1");
        QString expected = QString::fromUtf8(in.readAll());
        expected.replace("\r\n", "\n");
        // La tasa la calcula un reloj de 1 s: con el equipo cargado puede haber saltado o no.
        QString compared = actual;
        for (QString* text : {&compared, &expected})
            text->replace(QStringLiteral("tarjeta \"Frecuencia\" = \"—\""),
                          QStringLiteral("tarjeta \"Frecuencia\" = \"<tasa>\""));
        if (compared != expected) {
            const QStringList a = compared.split('\n');
            const QStringList e = expected.split('\n');
            for (int i = 0; i < std::max(a.size(), e.size()); ++i) {
                if (a.value(i) != e.value(i)) {
                    qWarning().noquote() << "primera diferencia en la línea" << i + 1
                                         << "\nesperado:" << e.value(i) << "\nobtenido:" << a.value(i);
                    break;
                }
            }
        }
        QCOMPARE(compared, expected);
    }
};

QTEST_MAIN(TestDashboardSnapshot)
#include "tst_dashboard_snapshot.moc"
