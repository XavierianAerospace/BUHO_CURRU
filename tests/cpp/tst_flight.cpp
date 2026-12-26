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
