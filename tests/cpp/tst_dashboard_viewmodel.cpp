// DashboardViewModel (Source_Files/DashboardViewModel.cpp) — Etapa 2, COD-01.
//
// La lógica de presentación de la ventana 2D, probada sin interfaz: qué se
// grafica, el texto de cada valor, el nivel de alerta, la ventana de tiempo, los
// rangos de los ejes y los textos de los indicadores.
#include "BuhoTestSupport.h"
#include "DashboardViewModel.h"
#include "SensorManager.h"

#include <QtTest>

#include <vector>

#include <cmath>
#include <limits>

using namespace buho_test;

namespace {

int chartIndex(const QString& name)
{
    const auto& specs = DashboardViewModel::charts();
    for (int i = 0; i < specs.size(); ++i)
        if (specs[i].name == name)
            return i;
    return -1;
}

const DashboardViewModel::ChartUpdate* find(const DashboardViewModel::SampleUpdate& u, const QString& name)
{
    for (const auto& c : u.charts)
        if (c.chart == chartIndex(name))
            return &c;
    return nullptr;
}

} // namespace

class TestDashboardViewModel : public QObject
{
    Q_OBJECT

private slots:
    void tenChartsInTheGridOrder()
    {
        const auto& specs = DashboardViewModel::charts();
        QCOMPARE(specs.size(), 10);
        QCOMPARE(specs[0].name, QString("Roll"));
        QCOMPARE(specs[0].row, 0);
        QCOMPARE(specs[0].column, 0);
        QCOMPARE(specs[9].name, QString("Temperatura"));
        QCOMPARE(specs[9].row, 2);
        QCOMPARE(specs[9].column, 1);
        QSet<QPair<int, int>> cells;
        for (const ChartSpec& s : specs)
            cells.insert({s.row, s.column});
        QCOMPARE(cells.size(), 10);   // ninguna celda repetida
    }

    void validSampleProducesTextsAndAdvancesTime()
    {
        DashboardViewModel model;
        const auto first = model.onSample(sample(0));
        QCOMPARE(first.charts.size(), 10);
        const auto* roll = find(first, "Roll");
        QVERIFY(roll);
        QCOMPARE(roll->t, 0.0);
        QCOMPARE(roll->value, 1.0);
        QCOMPARE(roll->text, QString("Roll: 1.00 °"));
        QCOMPARE(roll->alertLevel, int(RangeChecker::OK));
        QCOMPARE(first.servos, (QStringList{"45°", "45°", "45°", "45°"}));
        QCOMPARE(first.gpsDate, QString("2001-02-03"));
        QVERIFY(first.packet.startsWith("Paquete: 4.62834567,-74.06412345,2001-02-03"));

        // DAT-13 invertida (Etapa 3): el eje X está en segundos (sample(1) llega
        // 200 ms después), no en número de muestra.
        const auto second = model.onSample(sample(1));
        QCOMPARE(find(second, "Roll")->t, 0.2);
    }

    // DAT-13 (criterio): con el simulador a 5 Hz, la ventana de 5 s muestra 5 s de
    // datos (26 muestras, de t - 5 a t). Antes mostraba 5 muestras: 1 s.
    void fiveSecondWindowShowsFiveSeconds()
    {
        DashboardViewModel model;
        std::vector<double> times;
        for (int i = 0; i < 60; ++i)   // 12 s a 5 Hz
            times.push_back(find(model.onSample(sample(i)), "Roll")->t);
        QCOMPARE(times.back(), 11.8);
        const auto range = DashboardViewModel::xRange(times.back(), DashboardViewModel::windowSecondsAt(0));
        QCOMPARE(range.second - range.first, 5.0);
        int visible = 0;
        for (double t : times)
            visible += (t >= range.first - 1e-9 && t <= range.second + 1e-9) ? 1 : 0;
        QCOMPARE(visible, 26);
    }

    // El tiempo nunca va hacia atrás (las gráficas necesitan X ordenado).
    void timeNeverGoesBackwards()
    {
        DashboardViewModel model;
        model.onSample(sample(5));
        SensorData earlier = sample(2);
        QCOMPARE(find(model.onSample(sample(7)), "Roll")->t, 0.4);
        QCOMPARE(find(model.onSample(earlier), "Roll")->t, 0.4);
    }

    // DAT-08: un dato inválido o ausente no se grafica (antes se dibujaba un 0).
    void missingOrInvalidValuesAreNotPlotted()
    {
        DashboardViewModel model;
        SensorData d = sample(0);
        d.pressure = std::numeric_limits<float>::quiet_NaN();     // trama de 15 campos
        d.invalidMask |= fieldBit(SensorField::Latitude);
        d.Servo2 = std::numeric_limits<float>::quiet_NaN();
        d.date.clear();
        const auto u = model.onSample(d);
        QVERIFY(!find(u, "Presión"));
        QVERIFY(!find(u, "Latitud"));
        QVERIFY(find(u, "Longitud"));
        QCOMPARE(u.charts.size(), 8);
        QCOMPARE(u.servos[1], QString("—"));
        QCOMPARE(u.gpsDate, QString("—"));
    }

    void alertLevelsComeFromTheRangeChecker()
    {
        DashboardViewModel model;
        SensorData d = sample(0);
        d.Roll = 31.0f;    // aviso (> 30°)
        d.Yaw = 70.0f;     // crítico (> 60°)
        d.satellites = 4;  // aviso (< 5,5)
        const auto u = model.onSample(d);
        QCOMPARE(find(u, "Roll")->alertLevel, int(RangeChecker::Warning));
        QCOMPARE(find(u, "Yaw")->alertLevel, int(RangeChecker::Critical));
        QCOMPARE(find(u, "Satélites")->alertLevel, int(RangeChecker::Warning));
        QCOMPARE(find(u, "Presión")->alertLevel, int(RangeChecker::Warning));   // 752 hPa a nivel del mar

        RangeChecker bogota;
        QVERIFY(bogota.setPressureLimits(700, 800, 650, 850));
        DashboardViewModel site;
        site.setRangeChecker(bogota);
        QCOMPARE(find(site.onSample(sample(0)), "Presión")->alertLevel, int(RangeChecker::OK));
    }

    void resetRestartsTimeAtZero()
    {
        DashboardViewModel model;
        model.onSample(sample(0));
        model.onSample(sample(1));
        model.reset();
        QCOMPARE(find(model.onSample(sample(2)), "Roll")->t, 0.0);
        QCOMPARE(find(model.onSample(sample(3)), "Roll")->t, 0.2);
    }

    void textsMatchTheView()
    {
        const ChartSpec& alt = DashboardViewModel::charts()[chartIndex("AltDiff")];
        QCOMPARE(DashboardViewModel::emptyText(alt), QString("AltDiff: — m"));
        QCOMPARE(DashboardViewModel::valueText(alt, 123.456789), QString("AltDiff: 123.46 m"));
        QCOMPARE(DashboardViewModel::hoverText(alt, 6, 120), QString("t: 6.00 s\nv: 120.00 m"));
        QCOMPARE(DashboardViewModel::axisTitle(alt), QString("Metros (m)"));
        // UI-05 (Etapa 4): HDOP es adimensional (antes «°») y los satélites son un
        // recuento entero (antes «Conexiones», con 3 decimales).
        const ChartSpec& hdop = DashboardViewModel::charts()[chartIndex("HDOP")];
        const ChartSpec& sats = DashboardViewModel::charts()[chartIndex("Satélites")];
        QCOMPARE(DashboardViewModel::emptyText(hdop), QString("HDOP: —"));
        QCOMPARE(DashboardViewModel::valueText(hdop, 0.9), QString("HDOP: 0.90"));
        QCOMPARE(DashboardViewModel::axisTitle(hdop), QString("Dilución"));
        QCOMPARE(DashboardViewModel::valueText(sats, 9), QString("Satélites: 9"));
        QCOMPARE(DashboardViewModel::axisTitle(sats), QString("Satélites"));
        const ChartSpec& lat = DashboardViewModel::charts()[chartIndex("Latitud")];
        QCOMPARE(DashboardViewModel::valueText(lat, 4.62834567), QString("Latitud: 4.628346 °"));
        QCOMPARE(DashboardViewModel::servoText(0), QString("0°"));   // DAT-05: 0° es válido
        QCOMPARE(DashboardViewModel::servoText(std::nan("")), QString("—"));
    }

    void timeWindow()
    {
        const int expected[8] = {5, 10, 20, 30, 40, 50, 60, 0};
        for (int pos = 0; pos < 8; ++pos)
            QCOMPARE(DashboardViewModel::windowSecondsAt(pos), expected[pos]);
        QCOMPARE(DashboardViewModel::windowSecondsAt(-3), 5);   // fuera de rango: se acota
        QCOMPARE(DashboardViewModel::windowSecondsAt(99), 0);
        QCOMPARE(DashboardViewModel::windowLabel(0), QString("Ventana: Máx"));
        QCOMPARE(DashboardViewModel::windowLabel(20), QString("Ventana: 20 s"));
        QCOMPARE(DashboardViewModel::xRange(9, 0), (std::pair<double, double>(0, 9)));
        QCOMPARE(DashboardViewModel::xRange(9, 5), (std::pair<double, double>(4, 9)));
        QCOMPARE(DashboardViewModel::xRange(3, 5), (std::pair<double, double>(0, 3)));   // nunca negativo
    }

    // El eje Y: el primer valor fija [v, v + 1]; después solo crece.
    void yAxisGrowsButNeverShrinks()
    {
        QCOMPARE(DashboardViewModel::yRangeWith(2, 2, 7), (std::pair<double, double>(7, 8)));
        QCOMPARE(DashboardViewModel::yRangeWith(0, 1, 752), (std::pair<double, double>(0, 752)));
        QCOMPARE(DashboardViewModel::yRangeWith(0, 752, 100), (std::pair<double, double>(0, 752)));
        QCOMPARE(DashboardViewModel::yRangeWith(-1, 1, -5), (std::pair<double, double>(-5, 1)));
    }

    void indicatorTexts()
    {
        QCOMPARE(DashboardViewModel::rateText(5, false), QString("5 Hz"));
        QCOMPARE(DashboardViewModel::rateText(0, false), QString("Sin datos"));
        QCOMPARE(DashboardViewModel::rateText(5, true), QString("Archivo"));
        QCOMPARE(DashboardViewModel::linkText(SensorManager::Open, "COM3"), QString(" COM3"));
        QCOMPARE(DashboardViewModel::linkText(SensorManager::Opening, "COM3"), QString(" COM3 (abriendo)"));
        QCOMPARE(DashboardViewModel::linkText(SensorManager::Reconnecting, "COM3"), QString(" COM3 (reconectando)"));
        QCOMPARE(DashboardViewModel::linkText(SensorManager::Closed, "COM3"), QString(" COM3 (cerrado)"));
        QCOMPARE(DashboardViewModel::reconfiguredText("COM7", true), QString(" COM7"));
        QCOMPARE(DashboardViewModel::reconfiguredText("COM9", false), QString(" COM9 (error)"));
    }
};

QTEST_GUILESS_MAIN(TestDashboardViewModel)
#include "tst_dashboard_viewmodel.moc"
