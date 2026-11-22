// RangeChecker (src/core/quality/RangeChecker.h): umbrales de alerta de los indicadores.
//
//   ARQ-06 (Etapa 2): las reglas se indexan por campo de la trama, no por el rótulo
//           de la UI; los umbrales no cambian.
//   DAT-17  sin configurar, la presión normal de Bogotá (~752 hPa) sigue siendo
//           advertencia; el sitio se configura con BUHO_PRESSURE_WARN / _CRIT.
//   Caracterización: el yaw se evalúa como desviación (±45°/±60°) aunque es un
//           rumbo de 0–360° (pendiente de revisar con el equipo).
#include "core/quality/RangeChecker.h"

#include <QtTest>

Q_DECLARE_METATYPE(RangeChecker::AlertLevel)
Q_DECLARE_METATYPE(SensorField)

class TestRangeChecker : public QObject
{
    Q_OBJECT

private slots:
    void defaultLevels_data()
    {
        QTest::addColumn<SensorField>("field");
        QTest::addColumn<double>("value");
        QTest::addColumn<RangeChecker::AlertLevel>("expected");

        QTest::newRow("presión 752 (Bogotá) -> Warning") << SensorField::Pressure << 752.0 << RangeChecker::Warning;
        QTest::newRow("presión 1013.25 -> OK") << SensorField::Pressure << 1013.25 << RangeChecker::OK;
        QTest::newRow("presión 650 -> Critical") << SensorField::Pressure << 650.0 << RangeChecker::Critical;
        QTest::newRow("satélites 6 -> OK") << SensorField::Satellites << 6.0 << RangeChecker::OK;
        QTest::newRow("satélites 5 -> Warning") << SensorField::Satellites << 5.0 << RangeChecker::Warning;
        QTest::newRow("satélites 3 -> Critical") << SensorField::Satellites << 3.0 << RangeChecker::Critical;
        QTest::newRow("HDOP 0.5 -> OK") << SensorField::Hdop << 0.5 << RangeChecker::OK;
        QTest::newRow("HDOP 2.5 -> Warning") << SensorField::Hdop << 2.5 << RangeChecker::Warning;
        QTest::newRow("HDOP 6 -> Critical") << SensorField::Hdop << 6.0 << RangeChecker::Critical;
        QTest::newRow("yaw 30 -> OK") << SensorField::Yaw << 30.0 << RangeChecker::OK;
        QTest::newRow("yaw 50 -> Warning") << SensorField::Yaw << 50.0 << RangeChecker::Warning;
        QTest::newRow("yaw 90 (rumbo este) -> Critical") << SensorField::Yaw << 90.0 << RangeChecker::Critical;
        QTest::newRow("roll 35 -> Warning") << SensorField::Roll << 35.0 << RangeChecker::Warning;
        QTest::newRow("roll -50 -> Critical") << SensorField::Roll << -50.0 << RangeChecker::Critical;
        QTest::newRow("pitch 40 -> Warning") << SensorField::Pitch << 40.0 << RangeChecker::Warning;
        QTest::newRow("AltDiff 600 -> Warning") << SensorField::AltDiff << 600.0 << RangeChecker::Warning;
        QTest::newRow("AltDiff 1200 -> Critical") << SensorField::AltDiff << 1200.0 << RangeChecker::Critical;
        QTest::newRow("AltDiff -15 -> Warning") << SensorField::AltDiff << -15.0 << RangeChecker::Warning;
        QTest::newRow("temperatura 50 -> Warning") << SensorField::Temperature << 50.0 << RangeChecker::Warning;
        QTest::newRow("temperatura -15 -> Critical") << SensorField::Temperature << -15.0 << RangeChecker::Critical;
        QTest::newRow("latitud: sin regla -> OK") << SensorField::Latitude << 95.0 << RangeChecker::OK;
        QTest::newRow("servo: sin regla -> OK") << SensorField::Servo1 << 500.0 << RangeChecker::OK;
    }
    void defaultLevels()
    {
        QFETCH(SensorField, field);
        QFETCH(double, value);
        QFETCH(RangeChecker::AlertLevel, expected);
        const RangeChecker checker;
        QCOMPARE(checker.check(field, value), expected);
    }

    // DAT-17: perfil de sitio por entorno; un valor mal formado se ignora.
    void pressureThresholdsAreConfigurable()
    {
        qputenv("BUHO_PRESSURE_WARN", "700,800");
        qputenv("BUHO_PRESSURE_CRIT", "650,850");
        {
            const RangeChecker bogota;
            QCOMPARE(bogota.check(SensorField::Pressure, 752.0), RangeChecker::OK);
            QCOMPARE(bogota.check(SensorField::Pressure, 820.0), RangeChecker::Warning);
            QCOMPARE(bogota.check(SensorField::Pressure, 600.0), RangeChecker::Critical);
        }
        qputenv("BUHO_PRESSURE_WARN", "800");          // mal formado
        qputenv("BUHO_PRESSURE_CRIT", "900,700");      // mín > máx
        {
            const RangeChecker fallback;
            QCOMPARE(fallback.check(SensorField::Pressure, 752.0), RangeChecker::Warning);
            QCOMPARE(fallback.check(SensorField::Pressure, 650.0), RangeChecker::Critical);
        }
        qunsetenv("BUHO_PRESSURE_WARN");
        qunsetenv("BUHO_PRESSURE_CRIT");
    }

    void setRangeOverridesDefault()
    {
        RangeChecker checker;
        checker.setRange(SensorField::Pressure, {700.0, 800.0, 650.0, 850.0});
        QCOMPARE(checker.check(SensorField::Pressure, 752.0), RangeChecker::OK);
    }
};

QTEST_GUILESS_MAIN(TestRangeChecker)
#include "tst_rangechecker.moc"
