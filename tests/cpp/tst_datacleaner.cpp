// DataCleaner (Source_Files/data/DataCleaner.cpp) — Etapa 1.
//
// Antes (Etapa 0, caracterización) estas pruebas fijaban los defectos medidos:
//   E1/E1b  el filtro 3σ con realimentación borraba un ascenso real (1/120 muestras)
//   E2      el yaw que cruzaba 360°→0° se sustituía por la media (2° -> 309,98°)
//   E3      un servo en 0° se reescribía a 90°
//   E4      los valores fuera de rango se sustituían por constantes sin marca
// Ahora la limpieza MARCA y nunca sustituye; las pruebas exigen lo contrario.
#include "BuhoTestSupport.h"

#include <QtTest>

#include <cmath>

using namespace buho_test;

namespace {

// Ruido determinista e independiente de la plataforma.
double padNoise(int i)
{
    static const double pattern[] = {0.04, -0.03, 0.05, -0.06, 0.02, -0.01, 0.03, -0.05};
    return pattern[i % 8];
}

struct AscentResult
{
    int changed = 0;          // muestras cuyo valor se modificó (debe ser 0)
    int suspects = 0;         // muestras marcadas como atípicas
    int lastSuspectIndex = 0; // índice (1..120) de la última marcada
};

AscentResult runAscent(bool noisyPad)
{
    DataCleaner cleaner;
    for (int i = 0; i < 20; ++i) {
        SensorData d = sample(i);
        d.AltDiff = noisyPad ? float(padNoise(i)) : 0.0f;
        assessOne(cleaner, d);
    }
    AscentResult r;
    for (int k = 1; k <= 120; ++k) {
        SensorData d = sample(20 + k);
        d.AltDiff = float(3.0 * k + (noisyPad ? padNoise(k) : 0.0));
        const SensorData out = assessOne(cleaner, d);
        if (out.AltDiff != d.AltDiff)
            ++r.changed;
        if (out.isSuspect(SensorField::AltDiff)) {
            ++r.suspects;
            r.lastSuspectIndex = k;
        }
    }
    return r;
}

void setField(SensorData& d, const QString& field, double v)
{
    if (field == "lat") d.latitude = v;
    else if (field == "lon") d.longitude = v;
    else if (field == "sats") d.satellites = int(v);
    else if (field == "hdop") d.hdop = float(v);
    else if (field == "roll") d.Roll = float(v);
    else if (field == "yaw") d.Yaw = float(v);
    else if (field == "alt_rel_m") d.AltDiff = float(v);
    else if (field == "servo1") d.Servo1 = float(v);
    else if (field == "servo2") d.Servo2 = float(v);
    else if (field == "press_hpa") d.pressure = float(v);
    else if (field == "temp_c") d.temperature = float(v);
    else QFAIL(qPrintable("campo desconocido: " + field));
}

SensorField fieldByName(const QString& name)
{
    for (int i = 0; i < int(SensorField::Count); ++i)
        if (name == QLatin1String(SensorData::fieldName(SensorField(i))))
            return SensorField(i);
    return SensorField::Count;
}

} // namespace

class TestDataCleaner : public QObject
{
    Q_OBJECT

private slots:
    // E1 invertida — DAT-01: el ascenso se conserva completo. Solo las primeras
    // muestras tras la plataforma quedan marcadas como atípicas (sin cambiar su valor).
    void ascentAfterNoisyPadKeepsEveryValue()
    {
        const AscentResult r = runAscent(true);
        qInfo("ascenso tras plataforma con ruido: %d/120 marcadas, la última en la muestra %d",
              r.suspects, r.lastSuspectIndex);
        QCOMPARE(r.changed, 0);
        QVERIFY2(r.suspects <= 12, qPrintable(QString("marcadas: %1").arg(r.suspects)));
        QVERIFY2(r.lastSuspectIndex <= 12, qPrintable(QString("última marcada: %1").arg(r.lastSuspectIndex)));
    }

    // E1b invertida — DAT-01: con la plataforma constante, ídem.
    void ascentAfterConstantPadKeepsEveryValue()
    {
        const AscentResult r = runAscent(false);
        qInfo("ascenso tras plataforma constante: %d/120 marcadas, la última en la muestra %d",
              r.suspects, r.lastSuspectIndex);
        QCOMPARE(r.changed, 0);
        QVERIFY2(r.lastSuspectIndex <= 12, qPrintable(QString("última marcada: %1").arg(r.lastSuspectIndex)));
    }

    // E2 invertida — DAT-06: el cruce 360°→0° no se marca ni se sustituye.
    void yawCrossingZeroIsNeitherFlaggedNorReplaced()
    {
        DataCleaner cleaner;
        float yaw = 250.0f;
        for (int i = 0; i < 80; ++i) {
            SensorData d = sample(i);
            d.Yaw = yaw;
            const SensorData out = assessOne(cleaner, d);
            QCOMPARE(out.Yaw, yaw);
            QVERIFY2(!out.isSuspect(SensorField::Yaw), qPrintable(QString("muestra %1 (yaw %2) marcada").arg(i).arg(yaw)));
            yaw += 2.0f;
            if (yaw >= 360.0f)
                yaw -= 360.0f;
        }
    }

    // E3 invertida — DAT-05: 0° y 180° son órdenes de servo válidas.
    void servoLimitsAreValid()
    {
        DataCleaner cleaner;
        SensorData d = sample();
        d.Servo1 = 0.0f;
        d.Servo2 = 180.0f;
        const SensorData out = assessOne(cleaner, d);
        QCOMPARE(out.Servo1, 0.0f);
        QCOMPARE(out.Servo2, 180.0f);
        QCOMPARE(out.invalidMask, 0u);
    }

    // E4 invertida — DAT-04: el valor original se conserva y el campo se marca inválido.
    void impossibleValueIsKeptAndFlagged_data()
    {
        QTest::addColumn<QString>("field");
        QTest::addColumn<double>("input");
        QTest::newRow("latitud 95") << "lat" << 95.0;
        QTest::newRow("latitud -95") << "lat" << -95.0;
        QTest::newRow("longitud 200") << "lon" << 200.0;
        QTest::newRow("satélites 150") << "sats" << 150.0;
        QTest::newRow("HDOP 0") << "hdop" << 0.0;
        QTest::newRow("roll 400") << "roll" << 400.0;
        QTest::newRow("yaw 400") << "yaw" << 400.0;
        QTest::newRow("AltDiff 60000") << "alt_rel_m" << 60000.0;
        QTest::newRow("servo 200") << "servo1" << 200.0;
        QTest::newRow("servo -5") << "servo2" << -5.0;
        QTest::newRow("presión 0") << "press_hpa" << 0.0;
        QTest::newRow("presión 2500") << "press_hpa" << 2500.0;
        QTest::newRow("temperatura -60") << "temp_c" << -60.0;
        QTest::newRow("temperatura 90") << "temp_c" << 90.0;
    }
    void impossibleValueIsKeptAndFlagged()
    {
        QFETCH(QString, field);
        QFETCH(double, input);
        DataCleaner cleaner;
        SensorData d = sample();
        setField(d, field, input);
        const SensorData out = assessOne(cleaner, d);
        const SensorField f = fieldByName(field);
        QCOMPARE(out.invalidMask, fieldBit(f));
        QVERIFY(std::isnan(out.numeric(f)));   // no se publica ni se grafica
        // El valor almacenado es el recibido, no una constante.
        SensorData stored = out;
        stored.invalidMask = 0;
        QVERIFY(std::fabs(stored.numeric(f) - input) < 1e-3);
    }

    // Mediciones reales que antes se "corregían": 0 satélites (sin fix) y HDOP 25
    // (geometría pobre) son válidos; el registro de errores los sigue anotando.
    void noFixValuesAreValidButLogged()
    {
        DataCleaner cleaner;
        SensorData d = sample();
        d.satellites = 0;
        d.hdop = 25.0f;
        std::string detail;
        const SensorData out = assessOne(cleaner, d, &detail);
        QCOMPARE(out.invalidMask, 0u);
        QCOMPARE(out.satellites, 0);
        QCOMPARE(out.hdop, 25.0f);
        QCOMPARE(QString::fromStdString(detail), QString::fromUtf8("Satélites HDOP "));
    }

    // Un campo ausente (presión en tramas de 15 campos) no es un error ni se inventa.
    void absentFieldIsNeitherInvalidNorInvented()
    {
        DataCleaner cleaner;
        SensorData d = sample();
        d.pressure = SensorData::kNaNf;
        const SensorData out = assessOne(cleaner, d);
        QCOMPARE(out.invalidMask, 0u);
        QVERIFY(std::isnan(out.pressure));
    }

    // Registro de errores: mismas reglas y texto que antes de la Etapa 1.
    void errorDetailKeepsLegacyRules()
    {
        DataCleaner cleaner;
        SensorData bad = sample();
        bad.latitude = 95.0;
        bad.longitude = 200.0;
        bad.satellites = 0;
        bad.hdop = 0.0f;
        std::string detail;
        assessOne(cleaner, bad, &detail);
        QCOMPARE(QString::fromStdString(detail), QString::fromUtf8("Latitud Longitud Satélites HDOP "));
        assessOne(cleaner, sample(), &detail);
        QVERIFY(detail.empty());
    }

    // Un pico aislado se marca como atípico pero se conserva; la muestra
    // siguiente, normal, no queda marcada como pico. Desde la Etapa 3 el detector
    // es Hampel con una ventana de 21 valores: la plataforma tiene 30 muestras.
    void spikeIsFlaggedButKept()
    {
        DataCleaner cleaner;
        for (int i = 0; i < 30; ++i) {
            SensorData d = sample(i);
            d.AltDiff = float(padNoise(i));
            assessOne(cleaner, d);
        }
        SensorData spike = sample(31);
        spike.AltDiff = 100.0f;
        const SensorData out = assessOne(cleaner, spike);
        QVERIFY(out.isSuspect(SensorField::AltDiff));
        QVERIFY(out.spikeMask & fieldBit(SensorField::AltDiff));
        QCOMPARE(out.AltDiff, 100.0f);
        SensorData next = sample(32);
        next.AltDiff = 0.02f;
        QVERIFY(!(assessOne(cleaner, next).spikeMask & fieldBit(SensorField::AltDiff)));
    }

    // reset() ("Reiniciar") vacía el historial: tras reset no hay base para marcar.
    void resetDiscardsStatisticalHistory()
    {
        DataCleaner cleaner;
        for (int i = 0; i < 30; ++i) {
            SensorData d = sample(i);
            d.AltDiff = float(padNoise(i));
            assessOne(cleaner, d);
        }
        SensorData jump = sample(31);
        jump.AltDiff = 100.0f;
        QVERIFY(assessOne(cleaner, jump).isSuspect(SensorField::AltDiff));
        cleaner.reset();
        QVERIFY(!assessOne(cleaner, jump).isSuspect(SensorField::AltDiff));
    }

    // Los valores inválidos no contaminan la estadística.
    void invalidValuesDoNotEnterHistory()
    {
        DataCleaner cleaner;
        for (int i = 0; i < 20; ++i) {
            SensorData d = sample(i);
            d.latitude = 95.0;   // inválida: no entra en el historial
            assessOne(cleaner, d);
        }
        QVERIFY(!assessOne(cleaner, sample(21)).isSuspect(SensorField::Latitude));
    }
};

QTEST_GUILESS_MAIN(TestDataCleaner)
#include "tst_datacleaner.moc"
