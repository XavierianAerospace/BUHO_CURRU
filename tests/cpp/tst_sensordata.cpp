// SensorData::serialize/deserialize (Header_Files/data/SensorData.h): texto que
// DataTopic publica en TCP 5000 y que leen las vistas y los visores Python.
//
// Etapa 1: el formato de una muestra válida no cambia (compatibilidad con los
// visores); un dato ausente o inválido se publica como campo VACÍO, nunca como 0.
#include "BuhoTestSupport.h"

#include <QtTest>

#include <cmath>

using namespace buho_test;

class TestSensorData : public QObject
{
    Q_OBJECT

private slots:
    // Formato publicado sin cambios: 17 campos, lat/lon con 8 decimales, el resto con 2.
    void validSampleKeepsThePublishedFormat()
    {
        QCOMPARE(sample().serialize(),
                 QString("4.62834567,-74.06412345,2001-02-03,04:05:06.000,0.00,9,0.90,1.00,1.00,10.00,"
                         "45.00,45.00,45.00,45.00,0.00,752.00,18.00"));
    }

    // Antes un registro vacío se publicaba como (0, 0) (DAT-10): ahora no tiene valores.
    void emptyRecordHasNoInventedValues()
    {
        QCOMPARE(SensorData{}.serialize(), QString(16, QChar(',')));
        QVERIFY(std::isnan(SensorData{}.numeric(SensorField::Satellites)));
    }

    void invalidAndAbsentFieldsArePublishedEmpty()
    {
        SensorData d = sample();
        d.latitude = 95.0;
        d.invalidMask = fieldBit(SensorField::Latitude) | fieldBit(SensorField::Satellites);
        d.pressure = SensorData::kNaNf;
        const QStringList f = d.serialize().split(',');
        QCOMPARE(f.size(), 17);
        QCOMPARE(f[0], QString());                 // inválida: no se publica
        QCOMPARE(f[1], QString("-74.06412345"));
        QCOMPARE(f[5], QString());                 // satélites inválidos
        QCOMPARE(f[15], QString());                // presión ausente
        QCOMPARE(f[16], QString("18.00"));
    }

    // E7 invertida — DAT-08: un campo ilegible queda sin valor y se informa (ok = false).
    void deserializeNeverTurnsUnreadableFieldsIntoZero()
    {
        bool ok = true;
        const SensorData s = SensorData::deserialize(
            "4.6X83,-74.064,2026-11-20,15:00:00,1.0,9,0.9,1,2,3,45,45,45,45,10.5", &ok);
        QCOMPARE(ok, false);
        QVERIFY(std::isnan(s.latitude));
        QCOMPARE(s.longitude, -74.064);
        QCOMPARE(s.AltDiff, 10.5f);
    }

    // E7 invertida: una línea corta ya no produce un registro aparentemente válido.
    void deserializeReportsShortLines()
    {
        bool ok = true;
        const SensorData s = SensorData::deserialize("4.6283,-74.064,2026-11-20", &ok);
        QCOMPARE(ok, false);
        QVERIFY(std::isnan(s.AltDiff));
    }

    void deserializeReadsEmptyFieldsAsMissing()
    {
        bool ok = false;
        const SensorData s = SensorData::deserialize(
            ",-74.06412345,2001-02-03,04:05:06.000,0.00,,0.90,1.00,1.00,10.00,45.00,45.00,45.00,45.00,0.00,,", &ok);
        QCOMPARE(ok, true);
        QVERIFY(std::isnan(s.numeric(SensorField::Latitude)));
        QVERIFY(std::isnan(s.numeric(SensorField::Satellites)));
        QVERIFY(std::isnan(s.numeric(SensorField::Pressure)));
        QCOMPARE(s.numeric(SensorField::Longitude), -74.06412345);
    }

    // Ida y vuelta del texto publicado: 2 decimales para los float, 8 para lat/lon.
    void roundTripKeepsPublishedPrecision()
    {
        SensorData d = sample();
        d.Roll = 1.234567f;
        d.AltDiff = 123.456f;
        bool ok = false;
        const SensorData back = SensorData::deserialize(d.serialize(), &ok);
        QVERIFY(ok);
        QCOMPARE(back.Roll, 1.23f);
        QCOMPARE(back.AltDiff, 123.46f);
        QCOMPARE(back.latitude, 4.62834567);
        QCOMPARE(back.date, d.date);
    }

    void numericHidesInvalidValues()
    {
        SensorData d = sample();
        d.invalidMask = fieldBit(SensorField::Yaw);
        QVERIFY(std::isnan(d.numeric(SensorField::Yaw)));
        QCOMPARE(d.numeric(SensorField::Roll), 1.0);
        QCOMPARE(d.Yaw, 10.0f);   // el valor original sigue disponible
    }
};

QTEST_GUILESS_MAIN(TestSensorData)
#include "tst_sensordata.moc"
