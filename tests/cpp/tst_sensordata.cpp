// Caracterización de SensorData::serialize/deserialize (Header_Files/data/SensorData.h):
// el texto que DataTopic publica en TCP 5000 y que leen los visores Python.
//
//   E7  DAT-08  un campo corrupto se convierte en 0 sin error; una línea corta
//               produce un registro en ceros
#include "BuhoTestSupport.h"

#include <QtTest>

using namespace buho_test;

class TestSensorData : public QObject
{
    Q_OBJECT

private slots:
    // Formato publicado: 17 campos, lat/lon con 8 decimales, el resto con 2.
    void serializeUsesEightDecimalsForPositionAndTwoForTheRest()
    {
        QCOMPARE(sample().serialize(),
                 QString("4.62834567,-74.06412345,2001-02-03,04:05:06.000,0.00,9,0.90,1.00,1.00,10.00,"
                         "45.00,45.00,45.00,45.00,0.00,752.00,18.00"));
    }

    // Lo que publica SensorManager::clearData ("Reiniciar"): un registro en ceros
    // indistinguible de una posición real en (0, 0).
    void defaultRecordSerializesToZeros()
    {
        QCOMPARE(SensorData{}.serialize(),
                 QString("0.00000000,0.00000000,,,0.00,0,0.00,0.00,0.00,0.00,0.00,0.00,0.00,0.00,0.00,0.00,0.00"));
    }

    // E7 — DAT-08: el campo corrupto se convierte en 0 sin ninguna señal de error.
    void deserializeTurnsCorruptFieldIntoZero()
    {
        const SensorData s = SensorData::deserialize(
            "4.6X83,-74.064,2026-11-20,15:00:00,1.0,9,0.9,1,2,3,45,45,45,45,10.5");
        QCOMPARE(s.latitude, 0.0);
        QCOMPARE(s.longitude, -74.064);
        QCOMPARE(s.AltDiff, 10.5f);
    }

    // E7: una línea de 3 campos produce igualmente un registro (todo en cero).
    void deserializeAcceptsShortLineAsZeroRecord()
    {
        const SensorData s = SensorData::deserialize("4.6283,-74.064,2026-11-20");
        QCOMPARE(s.latitude, 0.0);
        QCOMPARE(s.longitude, 0.0);
        QVERIFY(s.date.empty());
        QCOMPARE(s.satellites, 0);
    }

    // Con 15 campos presión y temperatura quedan en 0 (no "desconocido").
    void deserializeWith15FieldsLeavesPressureAndTemperatureAtZero()
    {
        const SensorData s = SensorData::deserialize(
            "4.62834567,-74.06412345,2026-11-20,15:00:00,1.0,9,0.9,1,2,3,45,45,45,45,10.5");
        QCOMPARE(s.latitude, 4.62834567);
        QCOMPARE(s.pressure, 0.0f);
        QCOMPARE(s.temperature, 0.0f);
    }

    // Ida y vuelta: los float se truncan a 2 decimales; lat/lon conservan 8.
    void roundTripKeepsTwoDecimalsForFloats()
    {
        SensorData d = sample();
        d.Roll = 1.234567f;
        d.AltDiff = 123.456f;
        const SensorData back = SensorData::deserialize(d.serialize());
        QCOMPARE(back.Roll, 1.23f);
        QCOMPARE(back.AltDiff, 123.46f);
        QCOMPARE(back.latitude, 4.62834567);
        QCOMPARE(back.longitude, -74.06412345);
        QCOMPARE(back.date, d.date);
    }
};

QTEST_GUILESS_MAIN(TestSensorData)
#include "tst_sensordata.moc"
