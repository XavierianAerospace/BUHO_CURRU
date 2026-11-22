// Caracterización de RangeChecker (Header_Files/data/RangeChecker.h): umbrales
// de alerta de los indicadores de la ventana principal.
//
//   DAT-17  sin configurar, la presión normal de Bogotá (~752 hPa) sigue siendo
//           advertencia; desde la Etapa 1 el sitio se configura con
//           BUHO_PRESSURE_WARN / BUHO_PRESSURE_CRIT (pressureThresholdsAreConfigurable)
//   El yaw se evalúa como desviación (±45°/±60°) aunque es un rumbo de 0–360°
//   Las claves son nombres de UI con tilde: "Presion" sin tilde no se evalúa
#include "core/quality/RangeChecker.h"

#include <QtTest>

Q_DECLARE_METATYPE(RangeChecker::AlertLevel)

class TestRangeChecker : public QObject
{
    Q_OBJECT

private slots:
    void defaultLevels_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<double>("value");
        QTest::addColumn<RangeChecker::AlertLevel>("expected");
        const auto u = [](const char* s) { return QString::fromUtf8(s); };

        QTest::newRow("presión 752 (Bogotá) -> Warning") << u("Presión") << 752.0 << RangeChecker::Warning;
        QTest::newRow("presión 1013.25 -> OK") << u("Presión") << 1013.25 << RangeChecker::OK;
        QTest::newRow("presión 650 -> Critical") << u("Presión") << 650.0 << RangeChecker::Critical;
        QTest::newRow("'Presion' sin tilde -> OK (clave desconocida)") << u("Presion") << 650.0 << RangeChecker::OK;
        QTest::newRow("satélites 6 -> OK") << u("Satélites") << 6.0 << RangeChecker::OK;
        QTest::newRow("satélites 5 -> Warning") << u("Satélites") << 5.0 << RangeChecker::Warning;
        QTest::newRow("satélites 3 -> Critical") << u("Satélites") << 3.0 << RangeChecker::Critical;
        QTest::newRow("HDOP 0.5 -> OK") << u("HDOP") << 0.5 << RangeChecker::OK;
        QTest::newRow("HDOP 2.5 -> Warning") << u("HDOP") << 2.5 << RangeChecker::Warning;
        QTest::newRow("HDOP 6 -> Critical") << u("HDOP") << 6.0 << RangeChecker::Critical;
        QTest::newRow("HDOP 0 (inválido) -> OK") << u("HDOP") << 0.0 << RangeChecker::OK;
        QTest::newRow("yaw 30 -> OK") << u("Yaw") << 30.0 << RangeChecker::OK;
        QTest::newRow("yaw 50 -> Warning") << u("Yaw") << 50.0 << RangeChecker::Warning;
        QTest::newRow("yaw 90 (rumbo este) -> Critical") << u("Yaw") << 90.0 << RangeChecker::Critical;
        QTest::newRow("roll 35 -> Warning") << u("Roll") << 35.0 << RangeChecker::Warning;
        QTest::newRow("roll -50 -> Critical") << u("Roll") << -50.0 << RangeChecker::Critical;
        QTest::newRow("AltDiff 600 -> Warning") << u("AltDiff") << 600.0 << RangeChecker::Warning;
        QTest::newRow("AltDiff 1200 -> Critical") << u("AltDiff") << 1200.0 << RangeChecker::Critical;
        QTest::newRow("AltDiff -15 -> Warning") << u("AltDiff") << -15.0 << RangeChecker::Warning;
        QTest::newRow("temperatura 50 -> Warning") << u("Temperatura") << 50.0 << RangeChecker::Warning;
        QTest::newRow("temperatura -15 -> Critical") << u("Temperatura") << -15.0 << RangeChecker::Critical;
        QTest::newRow("nombre desconocido -> OK") << u("Desconocido") << 1e9 << RangeChecker::OK;
    }
    void defaultLevels()
    {
        QFETCH(QString, name);
        QFETCH(double, value);
        QFETCH(RangeChecker::AlertLevel, expected);
        RangeChecker checker;
        QCOMPARE(checker.check(name, value), expected);
    }

    // DAT-17 (Etapa 1): perfil de sitio por entorno; un valor mal formado se ignora.
    void pressureThresholdsAreConfigurable()
    {
        const QString presion = QString::fromUtf8("Presión");
        qputenv("BUHO_PRESSURE_WARN", "700,800");
        qputenv("BUHO_PRESSURE_CRIT", "650,850");
        {
            RangeChecker bogota;
            QCOMPARE(bogota.check(presion, 752.0), RangeChecker::OK);
            QCOMPARE(bogota.check(presion, 820.0), RangeChecker::Warning);
            QCOMPARE(bogota.check(presion, 600.0), RangeChecker::Critical);
        }
        qputenv("BUHO_PRESSURE_WARN", "800");          // mal formado
        qputenv("BUHO_PRESSURE_CRIT", "900,700");      // mín > máx
        {
            RangeChecker fallback;
            QCOMPARE(fallback.check(presion, 752.0), RangeChecker::Warning);
            QCOMPARE(fallback.check(presion, 650.0), RangeChecker::Critical);
        }
        qunsetenv("BUHO_PRESSURE_WARN");
        qunsetenv("BUHO_PRESSURE_CRIT");
    }

    // Los rangos son configurables en código, aunque la UI no lo usa.
    void setRangeOverridesDefault()
    {
        RangeChecker checker;
        checker.setRange(QString::fromUtf8("Presión"), {700.0, 800.0, 650.0, 850.0});
        QCOMPARE(checker.check(QString::fromUtf8("Presión"), 752.0), RangeChecker::OK);
    }
};

QTEST_GUILESS_MAIN(TestRangeChecker)
#include "tst_rangechecker.moc"
