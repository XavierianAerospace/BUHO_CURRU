// Modo vuelo, sin interfaz: fases, datos derivados, estimación de caída y código QR.
//
// Los vuelos de prueba se calculan con las ecuaciones del movimiento, así que se
// sabe la respuesta exacta (apogeo, instante, punto de caída) con la que comparar.
#include "BuhoTestSupport.h"
#include "core/flight/FlightTracker.h"
#include "core/flight/GeoMath.h"
#include "core/flight/LandingPredictor.h"
#include "core/flight/QrCode.h"
#include "core/telemetry/PacketCounter.h"

#include <QCryptographicHash>
#include <QFile>
#include <QRandomGenerator>
#include <QtTest>

#include <cmath>
#include <functional>

using namespace buho_test;

namespace {

constexpr double kPadLat = 4.6286, kPadLon = -74.0646;

SensorData at(double t, double altitude, double lat = kPadLat, double lon = kPadLon, float pitch = 90.0f)
{
    SensorData d = sample();
    d.rxMonoNs = int64_t(t * 1e9);
    d.rxUtcMs = 1795000000000 + int64_t(t * 1000);
    d.latitude = lat;
    d.longitude = lon;
    d.AltDiff = float(altitude);
    d.Pitch = pitch;
    return d;
}

// 10 s en la rampa, subida balística a 100 m/s (apogeo 509,9 m a los 10,2 s) y
// descenso a 8 m/s hacia el este a 5 m/s.
struct Profile {
    static constexpr double padS = 10.0, v0 = 100.0, g = 9.80665, fall = 8.0, drift = 5.0;
    static double climbS() { return v0 / g; }
    static double apogee() { return v0 * v0 / (2 * g); }
    static double landS() { return padS + climbS() + apogee() / fall; }
    static double height(double t)
    {
        if (t < padS) return 0;
        t -= padS;
        if (t < climbS()) return v0 * t - g * t * t / 2;
        return std::max(0.0, apogee() - fall * (t - climbS()));
    }
    static GeoMath::Point position(double t)
    {
        const double start = padS + climbS();
        const double s = std::min(std::max(0.0, t - start), apogee() / fall);
        return GeoMath::destination({kPadLat, kPadLon}, 90.0, drift * s);
    }
};

std::vector<FlightEvent> fly(FlightTracker& tracker, double until, double hz = 5.0, double noise = 0.0, double offset = 0.0,
                             const std::function<void(double)>& each = {})
{
    QRandomGenerator rng(7);
    std::vector<FlightEvent> events;
    for (int i = 0; i / hz <= until; ++i) {
        const double t = i / hz;
        const GeoMath::Point p = Profile::position(t);
        const double n = noise * (2 * rng.generateDouble() - 1);
        for (const FlightEvent& e : tracker.update(at(t, Profile::height(t) + offset + n, p.latitude, p.longitude)))
            events.push_back(e);
        if (each)
            each(t);
    }
    return events;
}

} // namespace

class TestFlight : public QObject
{
    Q_OBJECT

private slots:
    void distancesAndBearings()
    {
        const GeoMath::Point bogota{4.6286, -74.0646}, medellin{6.2442, -75.5812};
        QVERIFY(std::fabs(GeoMath::distanceM(bogota, medellin) - 246000) < 1500);
        const double b = GeoMath::bearingDeg(bogota, medellin);
        QVERIFY(b > 315 && b < 319);
        for (double bearing : {0.0, 45.0, 170.0, 271.5}) {
            const GeoMath::Point p = GeoMath::destination(bogota, bearing, 1234.5);
            QVERIFY(std::fabs(GeoMath::distanceM(bogota, p) - 1234.5) < 0.01);
            QVERIFY(std::fabs(GeoMath::bearingDeg(bogota, p) - bearing) < 0.01);
        }
        // Al cruzar el antimeridiano la longitud sigue entre -180 y 180.
        QVERIFY(GeoMath::destination({0, 179.999}, 90, 1000).longitude < -179);
        QCOMPARE(GeoMath::compassIndex(350), 0);
        QCOMPARE(GeoMath::compassIndex(46), 1);
        QCOMPARE(GeoMath::compassIndex(-90), 6);
    }

    void phasesOfAKnownFlight_data()
    {
        QTest::addColumn<double>("hz");
        QTest::addColumn<double>("noise");
        QTest::addColumn<double>("offset");
        QTest::newRow("5 Hz limpio") << 5.0 << 0.0 << 0.0;
        QTest::newRow("5 Hz con ruido de 1 m") << 5.0 << 1.0 << 0.0;
        QTest::newRow("50 Hz con ruido de 1 m") << 50.0 << 1.0 << 0.0;
        QTest::newRow("2 Hz") << 2.0 << 0.0 << 0.0;
        QTest::newRow("AltDiff no empieza en cero") << 5.0 << 0.5 << 2600.0;
    }
    void phasesOfAKnownFlight()
    {
        QFETCH(double, hz);
        QFETCH(double, noise);
        QFETCH(double, offset);
        FlightTracker tracker;
        const std::vector<FlightEvent> e = fly(tracker, Profile::landS() + 15, hz, noise, offset);
        QCOMPARE(int(e.size()), 3);
        QCOMPARE(e[0].type, FlightEvent::Type::Liftoff);
        QCOMPARE(e[1].type, FlightEvent::Type::Apogee);
        QCOMPARE(e[2].type, FlightEvent::Type::Landing);
        const double step = 2.5 / hz;   // resolución de la telemetría y del filtro
        QVERIFY2(std::fabs(e[0].atS - Profile::padS) <= 0.3 + step, qPrintable(QString::number(e[0].atS)));
        QVERIFY2(std::fabs(e[1].tPlusS - Profile::climbS()) <= 0.8 + step, qPrintable(QString::number(e[1].tPlusS)));
        QVERIFY2(std::fabs(e[1].height - Profile::apogee()) <= 1.5 + 2 * noise + 10 / (hz * hz), qPrintable(QString::number(e[1].height)));
        QVERIFY2(std::fabs(e[2].atS - Profile::landS()) <= 2.0 + step, qPrintable(QString::number(e[2].atS)));
        const FlightState& s = tracker.state();
        QCOMPARE(s.phase, FlightPhase::Landed);
        QVERIFY(std::fabs(s.height) <= 1.0 + noise);
        QVERIFY(std::fabs(s.maxDescentSpeed - Profile::fall) < 2.5 + 2 * noise);
        const double expected = Profile::drift * Profile::apogee() / Profile::fall;   // 319 m al este
        QVERIFY2(std::fabs(s.distance - expected) < 5, qPrintable(QString::number(s.distance)));
        QVERIFY(std::fabs(s.bearing - 90) < 1);
    }

    // Sin despegue no hay fases inventadas: ni con ±5 m de ruido (el simulador
    // circular), ni con un pico aislado, ni sin altura.
    void nothingHappensOnTheGround()
    {
        FlightTracker tracker;
        QRandomGenerator rng(3);
        for (int i = 0; i < 3000; ++i) {
            const double spike = i % 500 == 499 ? 900.0 : 0.0;
            QVERIFY(tracker.update(at(i * 0.2, spike + 10 * rng.generateDouble() - 5)).empty());
        }
        QCOMPARE(tracker.state().phase, FlightPhase::Pad);
        QVERIFY(std::isnan(tracker.state().tPlusS));
        QVERIFY(std::isnan(tracker.state().maxHeight));

        FlightTracker blind;
        for (int i = 0; i < 100; ++i) {
            SensorData d = at(i * 0.2, 0);
            d.AltDiff = SensorData::kNaNf;
            blind.update(d);
        }
        QCOMPARE(blind.state().phase, FlightPhase::Unknown);
        QVERIFY(std::isnan(blind.state().height));
        QVERIFY(blind.state().positionKnown);   // la posición sigue sirviendo
    }

    // Un valor fuera de rango o sin satélites no cuenta como altura ni posición.
    void invalidDataIsIgnored()
    {
        FlightTracker tracker;
        for (int i = 0; i < 50; ++i)
            tracker.update(at(i * 0.2, 0));
        for (int i = 50; i < 80; ++i) {
            SensorData d = at(i * 0.2, 90000, 10, 10);
            d.invalidMask = fieldBit(SensorField::AltDiff);
            d.noFixMask = d.suspectMask = fieldBit(SensorField::Latitude) | fieldBit(SensorField::Longitude);
            tracker.update(d);
        }
        QCOMPARE(tracker.state().phase, FlightPhase::Pad);
        QVERIFY(GeoMath::distanceM(tracker.state().position, {kPadLat, kPadLon}) < 1);
    }

    // En órbita, el ruido de ±1 m a 400 km no es un apogeo.
    void orbitIsNotAnApogee()
    {
        FlightTracker tracker;
        QRandomGenerator rng(5);
        double t = 0;
        for (; t < 5; t += 0.2)
            tracker.update(at(t, 0));
        for (int i = 0; i < 100; ++i, t += 0.2)
            tracker.update(at(t, 4000.0 * i));
        for (int i = 0; i < 500; ++i, t += 0.2)
            tracker.update(at(t, 400000 + 2 * rng.generateDouble() - 1));
        QCOMPARE(tracker.state().phase, FlightPhase::Ascent);
        for (int i = 0; i < 20; ++i, t += 0.2)
            tracker.update(at(t, 400000 - 1000.0 * i));
        QCOMPARE(tracker.state().phase, FlightPhase::Descent);
        QVERIFY(std::fabs(tracker.state().maxHeight - 400000) < 5);
    }

    // Un corte de señal en pleno descenso no se toma por aterrizaje.
    void signalLossIsNotALanding()
    {
        FlightTracker tracker;
        fly(tracker, 30);
        QCOMPARE(tracker.state().phase, FlightPhase::Descent);
        const double h = Profile::height(45);
        for (int i = 0; i < 20; ++i)
            QVERIFY(tracker.update(at(45 + i * 0.2, h - 8 * 0.2 * i)).empty());
        QCOMPARE(tracker.state().phase, FlightPhase::Descent);
        QVERIFY(std::fabs(tracker.state().verticalSpeed + 8) < 0.5);
    }

    // --- Casos de la revisión independiente (2026-12-26)

    // Con cualquier periodo de trama, no solo los que dividen la ventana.
    void landingAtAnyRate_data()
    {
        QTest::addColumn<double>("dt");
        for (double dt : {0.02, 0.503, 0.82, 0.92, 1.01, 1.02, 1.08, 2.1})
            QTest::newRow(qPrintable(QString::number(dt))) << dt;
    }
    void landingAtAnyRate()
    {
        QFETCH(double, dt);
        FlightTracker tracker;
        QRandomGenerator rng(9);
        for (double t = 0; t < Profile::landS() + 40; t += dt)
            tracker.update(at(t + 0.03 * rng.generateDouble(), Profile::height(t) + rng.generateDouble() - 0.5));
        QCOMPARE(tracker.state().phase, FlightPhase::Landed);
        QCOMPARE(tracker.events().size(), std::size_t(3));
    }

    // Golpe del barómetro de 0,4 s al pasar Mach 1: ni apogeo falso ni máximo falso.
    void transonicPressureStepIsNotAnApogee_data()
    {
        QTest::addColumn<double>("step");
        QTest::addColumn<double>("hz");
        for (double step : {-400.0, 500.0})
            for (double hz : {5.0, 10.0, 20.0, 50.0})
                QTest::newRow(qPrintable(QString("%1 m a %2 Hz").arg(step).arg(hz))) << step << hz;
    }
    void transonicPressureStepIsNotAnApogee()
    {
        QFETCH(double, step);
        QFETCH(double, hz);
        FlightTracker tracker;
        const auto height = [](double u) {   // 4 s a 100 m/s², subida balística y paracaídas
            if (u < 0) return 0.0;
            if (u < 4) return 50 * u * u;
            const double c = u - 4, up = 400 / 9.80665;
            return c < up ? 800 + 400 * c - 9.80665 * c * c / 2 : 800 + 400 * up / 2 - 20 * (c - up);
        };
        for (int i = 0; i / hz < 75; ++i) {
            const double u = i / hz - 5;
            tracker.update(at(i / hz, height(u) + (u >= 3.4 && u < 3.8 ? step : 0)));
        }
        QCOMPARE(tracker.events().size(), std::size_t(2));
        const FlightEvent apogee = tracker.events()[1];
        QVERIFY2(std::fabs(apogee.tPlusS - (4 + 400 / 9.80665)) < 2.5, qPrintable(QString::number(apogee.tPlusS)));
        QVERIFY2(std::fabs(apogee.height - 8958) < 10, qPrintable(QString::number(apogee.height)));
    }

    // Una primera lectura mala, o el barómetro puesto a cero de nuevo, no fijan para
    // siempre una referencia falsa.
    void padReferenceRecovers()
    {
        const auto maximum = [](const std::function<double(double)>& offset) {
            FlightTracker tracker;
            for (int i = 0; i / 5.0 < 60; ++i)
                tracker.update(at(i / 5.0, (i / 5.0 < 40 ? 0 : Profile::height(i / 5.0 - 40 + Profile::padS)) + offset(i / 5.0)));
            return tracker.state().maxHeight;
        };
        const double expected = Profile::apogee();
        QVERIFY(std::fabs(maximum([](double t) { return t < 0.1 ? 300.0 : 0.0; }) - expected) < 3);
        QVERIFY(std::fabs(maximum([](double t) { return t < 20 ? t * 0.5 : 0.0; }) - expected) < 3);   // deriva y puesta a cero
    }

    // Tramas retenidas que llegan juntas no dan velocidades de miles de m/s.
    void burstsDoNotInventSpeed()
    {
        FlightTracker tracker;
        for (int i = 0; i / 5.0 < Profile::landS(); ++i) {
            const double t = i / 5.0;
            const bool held = t > 11 && t < 12.5;
            tracker.update(at(held ? 12.5 + (t - 12.5) * 0.004 : t, Profile::height(t)));
        }
        QVERIFY2(tracker.state().maxVerticalSpeed < 130, qPrintable(QString::number(tracker.state().maxVerticalSpeed)));
        QVERIFY2(tracker.state().maxDescentSpeed < 40, qPrintable(QString::number(tracker.state().maxDescentSpeed)));
    }

    // Abierta en pleno descenso: no dice «en la rampa» ni inventa altura o distancia.
    void openedInMidFlight()
    {
        FlightTracker tracker;
        for (int i = 0; i / 5.0 < Profile::landS() + 15 - 30; ++i) {
            const double t = 30 + i / 5.0;
            tracker.update(at(t, 2600 + Profile::height(t), Profile::position(t).latitude, Profile::position(t).longitude));
            if (i == 20) {
                QCOMPARE(tracker.state().phase, FlightPhase::Descent);
                QVERIFY(std::isnan(tracker.state().height));
                QVERIFY(std::isnan(tracker.state().distance));
                QVERIFY(std::fabs(tracker.state().verticalSpeed + 8) < 0.5);
                QVERIFY(!LandingPredictor::predict(tracker.state(), {}).valid());
            }
        }
        QCOMPARE(tracker.state().phase, FlightPhase::Landed);
        QVERIFY(tracker.state().positionKnown);
    }

    // Sin GPS en la rampa no hay distancia (antes salía la que hay al punto 0,0).
    void noDistanceWithoutAPad()
    {
        FlightTracker tracker;
        for (int i = 0; i / 5.0 < 25; ++i) {
            SensorData d = at(i / 5.0, Profile::height(i / 5.0));
            if (i / 5.0 < 14)
                d.noFixMask = d.suspectMask = fieldBit(SensorField::Latitude) | fieldBit(SensorField::Longitude);
            tracker.update(d);
        }
        QVERIFY(tracker.state().positionKnown && !tracker.state().padKnown);
        QVERIFY(std::isnan(tracker.state().distance));
        QVERIFY(std::isnan(LandingPredictor::predict(tracker.state(), {}).distanceFromPad));
    }

    // Se pierde el GPS y la altura sigue: la estimación se ensancha y luego se retira.
    void staleGpsIsNotAnEstimate()
    {
        FlightTracker tracker;
        double radiusFresh = 0, radiusStale = 0;
        for (int i = 0; i / 5.0 < 50; ++i) {
            const double t = i / 5.0;
            SensorData d = at(t, Profile::height(t), Profile::position(t).latitude, Profile::position(t).longitude);
            if (t > 30)
                d.latitude = d.longitude = SensorData::kNaN;
            tracker.update(d);
            const LandingEstimate e = LandingPredictor::predict(tracker.state(), {});
            if (i == 150) radiusFresh = e.radiusM;
            if (i == 175) radiusStale = e.radiusM;
            if (t > 41)
                QVERIFY(!e.valid());
        }
        QVERIFY(radiusFresh > 0 && radiusStale > radiusFresh);
    }

    // En pantalla, la altura máxima nunca es menor que la altura.
    void maximumIsNeverBelowTheHeight()
    {
        FlightTracker tracker;
        fly(tracker, Profile::landS(), 5.0, 0.5, 0.0, [&](double) {
            if (tracker.state().inFlight())
                QVERIFY(tracker.state().maxHeight >= tracker.state().height);
        });
        QCOMPARE(tracker.state().maxHeight, tracker.events()[1].height);
    }

    // Segunda revisión (2026-12-26)

    // Dos etapas: la segunda enciende después de confirmarse el apogeo de la primera.
    void secondStageWithdrawsTheApogee()
    {
        const auto height = [](double t) {   // apogeo a 100 m, cae 3,5 s, sube a 300 y baja
            t -= 5;
            if (t < 0) return 0.0;
            if (t < 5) return 100 - 4 * (5 - t) * (5 - t);
            if (t < 8.5) return 100 - 4 * (t - 5) * (t - 5);
            if (t < 13.5) return 51 + 49.8 * (t - 8.5);
            return std::max(0.0, 300 - 8 * (t - 13.5));
        };
        FlightTracker tracker;
        QStringList seen;
        for (int i = 0; i < 700; ++i)
            for (const FlightEvent& e : tracker.update(at(i / 10.0, height(i / 10.0))))
                seen << QStringList{"despegue", "apogeo", "aterrizaje"}[int(e.type)] + (e.withdrawn ? " retirado" : "");
        QVERIFY2(seen == (QStringList{"despegue", "apogeo", "apogeo retirado", "apogeo", "aterrizaje"}), qPrintable(seen.join(", ")));
        QCOMPARE(tracker.events().size(), std::size_t(3));
        QVERIFY(std::fabs(tracker.events()[1].height - 300) < 10);   // pico en punta: la mediana de 1 s lo recorta
    }

    // La señal se corta al despegar. Vuelve subiendo: hora aproximada, y se dice.
    // Vuelve cayendo: sin horas inventadas y sin mover la rampa detrás del cohete.
    void signalLostAtLiftoff_data()
    {
        QTest::addColumn<double>("until");
        QTest::addColumn<int>("events");
        QTest::newRow("vuelve subiendo") << 15.0 << 3;
        QTest::newRow("vuelve cayendo") << 26.0 << 1;
    }
    void signalLostAtLiftoff()
    {
        QFETCH(double, until);
        QFETCH(int, events);
        FlightTracker tracker;
        for (int i = 0; i / 5.0 < Profile::landS() + 15; ++i) {
            const double t = i / 5.0;
            if (t > 8 && t < until)
                continue;
            const GeoMath::Point p = Profile::position(t);
            tracker.update(at(t, Profile::height(t), p.latitude, p.longitude));
        }
        const FlightState& s = tracker.state();
        QCOMPARE(s.phase, FlightPhase::Landed);
        QCOMPARE(int(tracker.events().size()), events);
        QVERIFY(std::fabs(s.distance - 5 * Profile::apogee() / 8) < 5);
        if (events == 3) {
            QVERIFY(std::fabs(s.liftoffS - 10) < 2.5);
            QVERIFY(s.liftoffUncertaintyS > 6 && s.liftoffUncertaintyS < 8);
            QVERIFY(!s.maxHeightUncertain);
        } else {
            QVERIFY(std::isnan(s.liftoffS) && std::isnan(tracker.events()[0].tPlusS));
            QVERIFY(s.maxHeightUncertain && s.maxHeight > 400);
        }
    }

    // Se corta subiendo y vuelve con el cohete ya en tierra, con altímetro de 1 m.
    void signalBackOnTheGround()
    {
        FlightTracker tracker;
        for (int i = 0; i / 5.0 < Profile::landS() + 40; ++i) {
            const double t = i / 5.0;
            if (t > 15 && t < Profile::landS() + 3)
                continue;
            tracker.update(at(t, std::round(Profile::height(t))));
        }
        QCOMPARE(tracker.state().phase, FlightPhase::Landed);
        QCOMPARE(tracker.events().size(), std::size_t(3));
        QVERIFY(tracker.state().maxHeightUncertain && tracker.events()[1].uncertaintyS > 30);
    }

    // El USB entrega en bloques de 16 ms, o la radio retiene un segundo entero: las
    // velocidades son las del vuelo, no las de la entrega.
    void deliveryDoesNotChangeTheSpeed_data()
    {
        QTest::addColumn<double>("hz");
        QTest::addColumn<double>("block");
        for (double hz : {50.0, 100.0, 200.0})
            QTest::newRow(qPrintable(QString("USB a %1 Hz").arg(hz))) << hz << 0.016;
        for (double hz : {5.0, 10.0, 20.0})
            QTest::newRow(qPrintable(QString("radio a %1 Hz").arg(hz))) << hz << 1.0;
    }
    void deliveryDoesNotChangeTheSpeed()
    {
        QFETCH(double, hz);
        QFETCH(double, block);
        FlightTracker tracker;
        double fastest = 0;
        for (int i = 0; i / hz < Profile::landS() + 15; ++i) {
            const double t = i / hz, arrival = std::ceil(t / block) * block + (i % 64) * 1e-6;
            tracker.update(at(arrival, Profile::height(t)));
            if (tracker.state().phase == FlightPhase::Descent && t > 25)
                fastest = std::max(fastest, -tracker.state().verticalSpeed);
        }
        QCOMPARE(tracker.state().phase, FlightPhase::Landed);
        const double top = tracker.state().maxVerticalSpeed;
        QVERIFY2(top > 85 && top < 115, qPrintable(QString::number(top)));
        QVERIFY2(fastest < 16, qPrintable(QString::number(fastest)));
    }

    // Una trama perdida en el descenso no parece un tirón de velocidad.
    void aLostFrameDoesNotChangeTheSpeed()
    {
        FlightTracker tracker;
        for (int i = 0; i / 5.0 < Profile::landS() - 1; ++i) {
            const double t = i / 5.0;
            if (i % 11 == 3)
                continue;
            tracker.update(at(t, Profile::height(t)));
            if (t > 25)
                QVERIFY2(std::fabs(tracker.state().verticalSpeed + 8) < 0.2, qPrintable(QString::number(tracker.state().verticalSpeed)));
        }
    }

    // Un paracaídas muy grande: el apogeo no es un aterrizaje.
    void slowDescentIsNotALanding_data()
    {
        QTest::addColumn<double>("rate");
        for (double rate : {1.5, 2.0, 3.0})
            QTest::newRow(qPrintable(QString::number(rate))) << rate;
    }
    void slowDescentIsNotALanding()
    {
        QFETCH(double, rate);
        QRandomGenerator rng(3);
        FlightTracker tracker;
        const double up = std::sqrt(2 * 300 / Profile::g), land = 10 + up + 300 / rate;
        for (int i = 0; i / 5.0 < land + 15; ++i) {
            const double t = i / 5.0 - 10;
            const double h = t < 0 ? 0 : t < up ? 300 - Profile::g * (up - t) * (up - t) / 2 : std::max(0.0, 300 - rate * (t - up));
            tracker.update(at(i / 5.0, h + 0.6 * rng.generateDouble() - 0.3));
            QVERIFY2(tracker.state().phase != FlightPhase::Landed || i / 5.0 > land - 4, qPrintable(QString::number(i / 5.0)));
        }
        QCOMPARE(tracker.state().phase, FlightPhase::Landed);
    }

    // Quieto en una térmica el tiempo suficiente para darlo por aterrizado: al seguir
    // bajando se retira, y cuenta el de verdad.
    void falseLandingIsWithdrawn()
    {
        FlightTracker tracker;
        int withdrawn = 0;
        for (int i = 0; i / 5.0 < 150; ++i) {
            const double t = i / 5.0;
            const double h = t < 21 ? Profile::height(t) : t < 51 ? Profile::height(21) : std::max(0.0, Profile::height(21) - 8 * (t - 51));
            for (const FlightEvent& e : tracker.update(at(t, h)))
                withdrawn += e.withdrawn;
        }
        QCOMPARE(withdrawn, 1);
        QCOMPARE(tracker.state().phase, FlightPhase::Landed);
        QCOMPARE(tracker.events().size(), std::size_t(3));
        QVERIFY(std::fabs(tracker.events()[2].height) < 1);
    }

    // Tercera revisión (2026-12-26)

    // El enlace va más deprisa en vuelo que en la rampa, o en la rampa se perdía casi
    // todo: eso no son tramas retenidas, y la velocidad es la del vuelo.
    void fasterLinkInFlight_data()
    {
        QTest::addColumn<double>("padHz");
        QTest::addColumn<double>("hz");
        for (const auto& [a, b] : {std::pair{1.0, 5.0}, {1.0, 10.0}, {2.0, 10.0}, {2.0, 50.0}, {5.0, 50.0}, {5.0, 200.0}})
            QTest::newRow(qPrintable(QString("de %1 a %2 Hz").arg(a).arg(b))) << a << b;
    }
    void fasterLinkInFlight()
    {
        QFETCH(double, padHz);
        QFETCH(double, hz);
        for (double from : {4.0, 9.7, 10.4}) {
            FlightTracker tracker;
            for (double t = 0; t < Profile::landS() + 12; t += 1 / (t < from ? padHz : hz))
                tracker.update(at(t, Profile::height(t)));
            const double top = tracker.state().maxVerticalSpeed;
            QVERIFY2(top > 85 && top < 103, qPrintable(QString::number(top)));
            QCOMPARE(tracker.events().size(), std::size_t(3));
        }
    }

    // Una trama cada 1,3 u 8 s en la rampa (ahorro de batería) y 5 por segundo en vuelo:
    // la referencia no se va detrás del cohete.
    void slowBeaconOnThePad()
    {
        for (double every : {1.3, 8.0}) {
            for (double phase : {0.0, 0.4, 0.9}) {
                FlightTracker tracker;
                for (double t = -60 - phase; t < Profile::landS() + 12; t += t < Profile::padS ? every : 0.2)
                    tracker.update(at(t + 100, Profile::height(t)));
                QCOMPARE(tracker.events().size(), std::size_t(3));
                QVERIFY2(std::fabs(tracker.state().maxHeight - Profile::apogee()) < 3, qPrintable(QString::number(tracker.state().maxHeight)));
            }
        }
    }

    // El altímetro muere en vuelo y siguen llegando tramas: nada de «actual».
    void deadAltimeterIsNotTheCurrentHeight()
    {
        FlightTracker tracker;
        for (int i = 0; i / 5.0 < 30; ++i)
            tracker.update(at(i / 5.0, i / 5.0 < 14 ? Profile::height(i / 5.0) : SensorData::kNaN));
        QCOMPARE(tracker.state().phase, FlightPhase::Ascent);
        QVERIFY(std::isnan(tracker.state().height) && std::isnan(tracker.state().verticalSpeed));
        QVERIFY(tracker.state().maxHeight > 250);
        QVERIFY(!LandingPredictor::predict(tracker.state(), {}).valid());
    }

    // El perigeo de una órbita casi circular también está «quieto».
    void perigeeIsNotALanding()
    {
        FlightTracker tracker;
        for (int i = 0; i < 9000; ++i) {
            const double t = i;
            const double h = t < 10 ? 0 : t < 510 ? 400000 * (t - 10) / 500 : 400000 + 10000 * std::sin((t - 510) * 2 * M_PI / 5500);
            tracker.update(at(t, h));
        }
        QCOMPARE(tracker.state().phase, FlightPhase::Descent);
    }

    // Subir la rampa en un vehículo con un corte de radio no es un despegue.
    void carriedUphillIsNotALiftoff()
    {
        for (double gap : {0.0, 1.2, 4.0}) {
            FlightTracker tracker;
            for (int i = 0; i / 5.0 < 60; ++i) {
                const double t = i / 5.0;
                if (t > 14 && t < 14 + gap)
                    continue;
                tracker.update(at(t, std::clamp(2 * (t - 10), 0.0, 40.0)));
            }
            QCOMPARE(tracker.state().phase, FlightPhase::Pad);
            QVERIFY(std::fabs(tracker.state().height) < 1);   // la rampa, donde se quedó
        }
    }

    void truncatedCounterIsNotARestart()
    {
        PacketCounter c;
        double t = 0;
        for (int64_t p = 2900; p < 3200; ++p)
            c.add(p == 3000 ? 300 : p, t += 0.1);
        QCOMPARE(c.lost, int64_t(1));   // la dañada cuenta como una
    }

    void packetCounterIgnoresCorruptJumps()
    {
        PacketCounter c;
        double t = 0;
        for (int64_t p : {10, 11, 14, 91234, 15, 16})
            c.add(p, t += 0.2);
        QCOMPARE(c.lost, int64_t(2));
        c.add(0, t += 0.2);   // la aviónica se reinició
        c.add(1, t += 0.2);
        QCOMPARE(c.lost, int64_t(2));
        c.add(3001, t + 60);  // un minuto sin señal a 50 Hz
        QCOMPARE(c.lost, int64_t(3001));
    }

    void tiltIsMeasuredFromThePad()
    {
        FlightTracker tracker;
        for (int i = 0; i < 50; ++i)
            tracker.update(at(i * 0.2, 0, kPadLat, kPadLon, 88.0f));
        QVERIFY(std::fabs(tracker.tiltDeg(at(10, 0, kPadLat, kPadLon, 88.0f))) < 0.01);
        QVERIFY(std::fabs(tracker.tiltDeg(at(10, 0, kPadLat, kPadLon, 53.0f)) - 35) < 0.01);
        FlightTracker other;   // otra convención: vertical = 0
        for (int i = 0; i < 50; ++i)
            other.update(at(i * 0.2, 0, kPadLat, kPadLon, 359.0f));
        QVERIFY(std::fabs(other.tiltDeg(at(10, 0, kPadLat, kPadLon, 4.0f)) - 5) < 0.01);
    }

    void padCanBeMovedOnlyBeforeLiftoff()
    {
        FlightTracker tracker;
        QVERIFY(!tracker.setPadHere());   // sin datos
        fly(tracker, 8, 5, 0, 12);
        QVERIFY(tracker.setPadHere());
        QVERIFY(std::fabs(tracker.state().height) < 0.01);
        fly(tracker, 0);
        FlightTracker flying;
        fly(flying, 15);
        QVERIFY(!flying.setPadHere());
    }

    void landingEstimateMatchesTheRealLanding()
    {
        const GeoMath::Point real = Profile::position(1e9);
        FlightTracker tracker;
        double worst = 0;
        fly(tracker, Profile::landS() - 5, 5, 0, 0, [&](double t) {
            const LandingEstimate e = LandingPredictor::predict(tracker.state(), {});
            if (t < Profile::padS)
                QVERIFY(!e.valid());                 // sin apogeo esperado no se inventa
            if (t > Profile::padS + Profile::climbS() + 8) {
                QCOMPARE(e.basis, LandingEstimate::Basis::Measured);
                worst = std::max(worst, GeoMath::distanceM(e.point, real));
                QVERIFY(std::fabs(e.secondsToLanding - (Profile::landS() - t)) < 5);
            }
        });
        QVERIFY2(worst < 25, qPrintable(QString::number(worst)));
    }

    void landingEstimateFromPadAndLimits()
    {
        FlightTracker tracker;
        fly(tracker, 5);
        LandingInputs in;
        in.expectedApogeeM = 600;
        in.windSpeedMps = 4;
        in.windFromDeg = 270;   // del oeste: deriva al este
        in.descentRateMps = 6;
        const LandingEstimate e = LandingPredictor::predict(tracker.state(), in);
        QCOMPARE(e.basis, LandingEstimate::Basis::Configured);
        QVERIFY(std::fabs(e.distanceFromPad - 400) < 1);
        QVERIFY(std::fabs(e.bearingFromPad - 90) < 0.5);
        FlightState high = tracker.state();
        high.phase = FlightPhase::Descent;
        high.height = 200000;
        high.verticalSpeed = -500;
        QVERIFY(!LandingPredictor::predict(high, in).valid());   // el modelo no vale ahí
    }

    // Verificado con un lector independiente (OpenCV) el 2026-12-25; el resumen
    // fija el dibujo exacto. BUHO_QR_DUMP=<carpeta> vuelve a escribir los códigos.
    void qrCodes_data()
    {
        QTest::addColumn<QByteArray>("text");
        QTest::addColumn<int>("version");
        QTest::addColumn<QString>("sha");
        QTest::newRow("posicion") << QByteArray("https://maps.google.com/?q=4.628600,-74.064600") << 4 << "15bf5353ec331fce";
        QTest::newRow("corto") << QByteArray("XAE") << 1 << "bda2b441873b394a";
        QTest::newRow("movil") << QByteArray("http://192.168.100.200:8088/?k=0123456789abcdef0123456789abcdef") << 5 << "43ebee30219e60e0";
        QTest::newRow("version7") << QByteArray(120, 'x') << 7 << "b53dbde69056aac4";
        QTest::newRow("version10") << QByteArray(210, 'y') << 10 << "45695b149b86564e";
    }
    void qrCodes()
    {
        QFETCH(QByteArray, text);
        QFETCH(int, version);
        QFETCH(QString, sha);
        const QrCode qr = QrCode::encode(text);
        QCOMPARE(qr.version(), version);
        QByteArray bits;
        for (int y = 0; y < qr.size(); ++y) {
            for (int x = 0; x < qr.size(); ++x)
                bits += qr.dark(x, y) ? '1' : '0';
            bits += '\n';
        }
        const QString dump = qEnvironmentVariable("BUHO_QR_DUMP");
        if (!dump.isEmpty())
            QVERIFY(writeFile(dump + "/" + QTest::currentDataTag() + ".txt", text + "\n" + bits));
        QCOMPARE(QString::fromLatin1(QCryptographicHash::hash(bits, QCryptographicHash::Sha256).toHex().left(16)), sha);
    }
    void qrTooLongIsEmpty() { QCOMPARE(QrCode::encode(QByteArray(300, 'z')).size(), 0); }
};

QTEST_GUILESS_MAIN(TestFlight)
#include "tst_flight.moc"
