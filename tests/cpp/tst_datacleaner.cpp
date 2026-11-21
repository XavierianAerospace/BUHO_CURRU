// Caracterización de DataCleaner (Source_Files/data/DataCleaner.cpp).
//
// Fija el comportamiento ACTUAL, incluidos los defectos medidos en la auditoría:
//   E1/E1b  DAT-01  el filtro 3σ con realimentación oculta un ascenso real
//   E2      DAT-06  el yaw que cruza 360°→0° se sustituye por la media
//   E3      DAT-05  un servo en 0° (orden válida) se reescribe a 90°
//   E4      DAT-04  valores fuera de rango se sustituyen por constantes sin marca
// Cuando la Etapa 1 corrija cada defecto, la prueba se invierte en el mismo cambio.
#include "BuhoTestSupport.h"

#include <QtTest>

#include <cmath>

using namespace buho_test;

namespace {

// Ruido determinista e independiente de la plataforma (sin <random>, cuya
// distribución normal depende de la biblioteca estándar).
double padNoise(int i)
{
    static const double pattern[] = {0.04, -0.03, 0.05, -0.06, 0.02, -0.01, 0.03, -0.05};
    return pattern[i % 8];
}

struct AscentResult
{
    int unchanged = 0;      // muestras del ascenso que salen sin modificar
    float lastInput = 0;
    float lastCleaned = 0;
};

AscentResult runAscent(bool noisyPad)
{
    DataCleaner cleaner;
    for (int i = 0; i < 20; ++i) {
        SensorData d = sample(i);
        d.AltDiff = noisyPad ? float(padNoise(i)) : 0.0f;
        cleanOne(cleaner, d);
    }
    AscentResult r;
    for (int k = 1; k <= 120; ++k) {
        SensorData d = sample(20 + k);
        d.AltDiff = float(3.0 * k + (noisyPad ? padNoise(k) : 0.0));
        const SensorData out = cleanOne(cleaner, d);
        if (std::abs(out.AltDiff - d.AltDiff) < 0.01f)
            ++r.unchanged;
        r.lastInput = d.AltDiff;
        r.lastCleaned = out.AltDiff;
    }
    cleaner.reset();
    return r;
}

void setField(SensorData& d, const QString& field, double v)
{
    if (field == "latitude") d.latitude = v;
    else if (field == "longitude") d.longitude = v;
    else if (field == "satellites") d.satellites = int(v);
    else if (field == "hdop") d.hdop = float(v);
    else if (field == "Roll") d.Roll = float(v);
    else if (field == "Yaw") d.Yaw = float(v);
    else if (field == "AltDiff") d.AltDiff = float(v);
    else if (field == "Servo1") d.Servo1 = float(v);
    else if (field == "Servo2") d.Servo2 = float(v);
    else if (field == "pressure") d.pressure = float(v);
    else if (field == "temperature") d.temperature = float(v);
    else QFAIL(qPrintable("campo desconocido: " + field));
}

double getField(const SensorData& d, const QString& field)
{
    if (field == "latitude") return d.latitude;
    if (field == "longitude") return d.longitude;
    if (field == "satellites") return d.satellites;
    if (field == "hdop") return d.hdop;
    if (field == "Roll") return d.Roll;
    if (field == "Yaw") return d.Yaw;
    if (field == "AltDiff") return d.AltDiff;
    if (field == "Servo1") return d.Servo1;
    if (field == "Servo2") return d.Servo2;
    if (field == "pressure") return d.pressure;
    if (field == "temperature") return d.temperature;
    return std::nan("");
}

} // namespace

class TestDataCleaner : public QObject
{
    Q_OBJECT

private slots:
    // E1 — DAT-01: tras una fase en rampa con ruido, el ascenso de +3 m/muestra
    // queda prácticamente borrado: la media sustituye al valor y realimenta el
    // historial. Solo pasa una muestra, cuando el historial colapsa (σ ≈ 0).
    void altitudeAscentAfterNoisyPadIsMasked()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const AscentResult r = runAscent(true);
        QCOMPARE(r.unchanged, 1);
        QCOMPARE(qRound(r.lastInput), 360);
        QVERIFY2(r.lastCleaned < 20.0f, qPrintable(QString("último limpio = %1 m").arg(r.lastCleaned)));
    }

    // E1b — DAT-01: con la rampa perfectamente constante (σ = 0) solo pasa la
    // primera muestra del ascenso y el resto se fija cerca de la media.
    void altitudeAscentAfterConstantPadIsMasked()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const AscentResult r = runAscent(false);
        QCOMPARE(r.unchanged, 1);
        QCOMPARE(qRound(r.lastInput), 360);
        QVERIFY2(r.lastCleaned < 1.0f, qPrintable(QString("último limpio = %1 m").arg(r.lastCleaned)));
    }

    // E2 — DAT-06: el yaw es un ángulo circular pero se filtra como lineal.
    void yawCrossingZeroIsReplacedByLinearMean()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        DataCleaner cleaner;
        float yaw = 250.0f;
        QMap<int, float> cleaned;
        for (int i = 0; i < 80; ++i) {
            SensorData d = sample(i);
            d.Yaw = yaw;
            cleaned[i] = cleanOne(cleaner, d).Yaw;
            yaw += 2.0f;
            if (yaw >= 360.0f)
                yaw -= 360.0f;
        }
        cleaner.reset();
        // Antes del cruce el valor pasa intacto.
        QCOMPARE(cleaned[54], 358.0f);
        // Después del cruce (entrada 2°, 4°, ...) se publica la media lineal (~310°).
        QVERIFY(std::abs(cleaned[56] - 309.98f) < 0.05f);
        QVERIFY(std::abs(cleaned[66] - 318.59f) < 0.05f);
        for (int i = 55; i < 80; ++i)
            QVERIFY2(cleaned[i] > 300.0f, qPrintable(QString("muestra %1 -> %2").arg(i).arg(cleaned[i])));
    }

    // E3 — DAT-05: 0° es una orden de servo válida y se reescribe a 90°.
    void servoAtZeroIsRewrittenTo90()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        DataCleaner cleaner;
        SensorData d = sample();
        d.Servo1 = 0.0f;
        d.Servo2 = 180.0f;
        const SensorData out = cleanOne(cleaner, d);
        QCOMPARE(out.Servo1, 90.0f);
        QCOMPARE(out.Servo2, 180.0f);
    }

    // E4 — DAT-04: sustitución por constantes fabricadas, sin bandera de calidad.
    void outOfRangeValueIsReplacedByConstant_data()
    {
        QTest::addColumn<QString>("field");
        QTest::addColumn<double>("input");
        QTest::addColumn<double>("expected");
        QTest::newRow("latitud 95 -> 0") << "latitude" << 95.0 << 0.0;
        QTest::newRow("latitud -95 -> 0") << "latitude" << -95.0 << 0.0;
        QTest::newRow("longitud 200 -> 0") << "longitude" << 200.0 << 0.0;
        QTest::newRow("satélites 0 -> 4") << "satellites" << 0.0 << 4.0;
        QTest::newRow("satélites 150 -> 4") << "satellites" << 150.0 << 4.0;
        QTest::newRow("HDOP 0 -> 1.5") << "hdop" << 0.0 << 1.5;
        QTest::newRow("HDOP 25 -> 1.5") << "hdop" << 25.0 << 1.5;
        QTest::newRow("roll 400 -> 0") << "Roll" << 400.0 << 0.0;
        QTest::newRow("yaw 400 -> 0") << "Yaw" << 400.0 << 0.0;
        QTest::newRow("AltDiff 60000 -> 0") << "AltDiff" << 60000.0 << 0.0;
        QTest::newRow("servo 200 -> 90") << "Servo1" << 200.0 << 90.0;
        QTest::newRow("servo -5 -> 90") << "Servo2" << -5.0 << 90.0;
        QTest::newRow("presión 0 -> 1013.25") << "pressure" << 0.0 << 1013.25;
        QTest::newRow("presión 2500 -> 1013.25") << "pressure" << 2500.0 << 1013.25;
        QTest::newRow("temperatura -60 -> 25") << "temperature" << -60.0 << 25.0;
        QTest::newRow("temperatura 90 -> 25") << "temperature" << 90.0 << 25.0;
    }
    void outOfRangeValueIsReplacedByConstant()
    {
        QFETCH(QString, field);
        QFETCH(double, input);
        QFETCH(double, expected);
        Workspace ws;
        QVERIFY(ws.isValid());
        DataCleaner cleaner;
        SensorData d = sample();
        setField(d, field, input);
        const SensorData out = cleanOne(cleaner, d);
        QVERIFY2(std::abs(getField(out, field) - expected) < 1e-4,
                 qPrintable(QString("%1: %2 -> %3").arg(field).arg(input).arg(getField(out, field))));
    }

    // E4 — solo latitud, longitud, satélites y HDOP se registran como error, con
    // los valores originales; el resto de correcciones no deja rastro.
    void invalidSampleIsLoggedWithOriginalValues()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        DataCleaner cleaner;
        SensorData bad = sample();
        bad.latitude = 95.0;
        bad.longitude = 200.0;
        bad.satellites = 0;
        bad.hdop = 0.0f;
        bad.pressure = 0.0f;   // corregida a 1013.25 pero no registrada
        cleanOne(cleaner, bad);
        cleaner.reset();
        const QStringList lines = readLines(ws.path("data/errores_sensores.csv"));
        QCOMPARE(lines.size(), 2);
        QCOMPARE(lines[0], QString::fromUtf8("Latitud,Longitud,Fecha,HoraCompleta,Satélites,HDOP,ERROR"));
        QCOMPARE(lines[1], QString::fromUtf8("95,200,2001-02-03,04:05:06.000,0,0,Latitud Longitud Satélites HDOP "));
    }

    // El archivo de errores se crea con encabezado aunque no haya errores.
    void errorFileIsCreatedOnFirstSample()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        DataCleaner cleaner;
        cleanOne(cleaner, sample());
        cleaner.reset();
        const QStringList lines = readLines(ws.path("data/errores_sensores.csv"));
        QCOMPARE(lines.size(), 1);
    }

    // reset() (botón "Reiniciar" vía SensorManager::clearData) vacía el historial:
    // después de reset un salto deja de enmascararse.
    void resetDiscardsStatisticalHistory()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        DataCleaner cleaner;
        for (int i = 0; i < 20; ++i) {
            SensorData d = sample(i);
            d.AltDiff = float(padNoise(i));
            cleanOne(cleaner, d);
        }
        SensorData jump = sample(21);
        jump.AltDiff = 100.0f;
        QVERIFY(cleanOne(cleaner, jump).AltDiff < 1.0f);   // enmascarado
        cleaner.reset();
        QCOMPARE(cleanOne(cleaner, jump).AltDiff, 100.0f);   // tras reset pasa
        cleaner.reset();
    }
};

QTEST_GUILESS_MAIN(TestDataCleaner)
#include "tst_datacleaner.moc"
