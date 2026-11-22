// Contrato de telemetría v1 (src/core/telemetry/TelemetryV1.cpp) — Etapa 2, COM-03.
//
// Antes: CSV posicional sin versión, secuencia, hora de recepción ni calidad.
// Aquí se comprueba el formato de cada mensaje y se fija una referencia
// (tests/fixtures/contract_v1/messages.jsonl) que la prueba Python
// test_contract_v1.py valida contra el esquema
// docs/05-Communication/schemas/telemetry-v1.schema.json: el mismo contrato,
// probado en C++ y en Python. Se graba con BUHO_RECORD_CONTRACT=1.
#include "BuhoTestSupport.h"
#include "core/telemetry/TelemetryV1.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimeZone>
#include <QtTest>

#include <limits>

using namespace buho_test;

namespace {

const QString kFixture = QStringLiteral(BUHO_FIXTURES_DIR "/contract_v1/messages.jsonl");
const QString kSession = QStringLiteral("00000000-0000-4000-8000-000000000001");
const QDateTime kNow = QDateTime::fromMSecsSinceEpoch(1795000000000, QTimeZone(QTimeZone::UTC));

QJsonObject parse(const QByteArray& line)
{
    return QJsonDocument::fromJson(line).object();
}

SensorData degraded()
{
    SensorData d = sample(1);
    d.invalidMask |= fieldBit(SensorField::Latitude);       // fuera de rango: no se publica
    d.pressure = std::numeric_limits<float>::quiet_NaN();   // trama de 15 campos
    d.temperature = std::numeric_limits<float>::quiet_NaN();
    d.suspectMask |= fieldBit(SensorField::Yaw);            // atípico: se publica marcado
    d.Servo3 = std::numeric_limits<float>::quiet_NaN();
    d.utc_time.clear();                                     // sin hora GPS
    return d;
}

// Fila reproducida de un archivo anterior a la Etapa 1: sin hora de recepción;
// t_rx_mono_ns es el tiempo de reproducción (Etapa 3).
SensorData legacyReplay()
{
    SensorData d = sample(3);
    d.replayed = true;
    d.rxUtcMs = 0;
    d.rxMonoNs = 3 * 200000000LL;
    return d;
}

QList<QByteArray> referenceMessages()
{
    SensorData replay = sample(2);
    replay.replayed = true;
    return {
        TelemetryV1::hello(kNow, 1000),
        TelemetryV1::sessionStarted(kSession, false, kNow),
        TelemetryV1::telemetry(sample(0), kSession),
        TelemetryV1::telemetry(degraded(), kSession),
        TelemetryV1::sessionStarted(kSession, true, kNow),
        TelemetryV1::telemetry(replay, kSession),
        TelemetryV1::heartbeat(kNow, kSession, 5.0, 120, 2, 3),
        TelemetryV1::heartbeat(kNow, QString(), 0.0, -1, 0, 0),
        TelemetryV1::telemetry(legacyReplay(), kSession),
    };
}

} // namespace

class TestTelemetryV1 : public QObject
{
    Q_OBJECT

private slots:
    void eachMessageIsOneJsonLine()
    {
        for (const QByteArray& m : referenceMessages()) {
            QVERIFY(m.endsWith('\n'));
            QCOMPARE(m.count('\n'), 1);
            QJsonParseError error{};
            QJsonDocument::fromJson(m, &error);
            QCOMPARE(error.error, QJsonParseError::NoError);
            QCOMPARE(parse(m).value("v").toInt(), 1);
        }
    }

    void validSampleCarriesTimesFieldsAndQuality()
    {
        const QJsonObject m = parse(TelemetryV1::telemetry(sample(0), kSession));
        QCOMPARE(m.value("type").toString(), QString("telemetry"));
        QCOMPARE(m.value("session").toString(), kSession);
        QCOMPARE(m.value("seq").toInt(), 1);
        QCOMPARE(m.value("mode").toString(), QString("live"));
        QCOMPARE(m.value("t_rx_utc").toString(), TelemetryV1::isoUtc(1795000000000));
        QVERIFY(m.value("t_rx_utc").toString().endsWith("Z"));
        QCOMPARE(m.value("t_gps").toString(), QString("2001-02-03T04:05:06.000Z"));
        const QJsonObject f = m.value("fields").toObject();
        QCOMPARE(f.value("lat").toDouble(), 4.62834567);        // precisión completa (DAT-02)
        QCOMPARE(f.value("lon").toDouble(), -74.06412345);
        QCOMPARE(f.value("sats").toInt(), 9);
        QCOMPARE(f.value("hdop").toDouble(), 0.9);              // no 0.8999999761581421
        QCOMPARE(f.value("press_hpa").toDouble(), 752.0);
        QCOMPARE(f.value("servo").toArray().size(), 4);
        const QJsonObject q = m.value("quality").toObject();
        for (const QString& key : q.keys())
            if (key != "servo")
                QCOMPARE(q.value(key).toString(), QString("ok"));
    }

    // Nunca un valor inventado: null y la calidad explica por qué.
    void missingInvalidAndSuspectValues()
    {
        const QJsonObject m = parse(TelemetryV1::telemetry(degraded(), kSession));
        const QJsonObject f = m.value("fields").toObject();
        const QJsonObject q = m.value("quality").toObject();
        QVERIFY(f.value("lat").isNull());
        QCOMPARE(q.value("lat").toString(), QString("out_of_range"));
        QVERIFY(f.value("press_hpa").isNull());
        QCOMPARE(q.value("press_hpa").toString(), QString("missing"));
        QCOMPARE(f.value("yaw").toDouble(), 10.0);
        QCOMPARE(q.value("yaw").toString(), QString("suspect"));
        QVERIFY(f.value("servo").toArray().at(2).isNull());
        QCOMPARE(q.value("servo").toArray().at(2).toString(), QString("missing"));
        QVERIFY(m.value("t_gps").isNull());
    }

    // Etapa 3: sin hora de recepción, t_rx_utc es null (antes, 1970-01-01).
    void unknownReceptionTimeIsNull()
    {
        const QJsonObject m = parse(TelemetryV1::telemetry(legacyReplay(), kSession));
        QVERIFY(m.contains("t_rx_utc"));
        QVERIFY(m.value("t_rx_utc").isNull());
        QCOMPARE(m.value("t_rx_mono_ns").toDouble(), 600000000.0);
        QCOMPARE(m.value("mode").toString(), QString("replay"));
    }

    void replayedSamplesSayReplay()
    {
        SensorData d = sample(0);
        d.replayed = true;
        QCOMPARE(parse(TelemetryV1::telemetry(d, kSession)).value("mode").toString(), QString("replay"));
        QCOMPARE(parse(TelemetryV1::sessionStarted(kSession, true, kNow)).value("mode").toString(), QString("replay"));
    }

    void controlMessages()
    {
        const QJsonObject hello = parse(TelemetryV1::hello(kNow, 1000));
        QCOMPARE(hello.value("type").toString(), QString("hello"));
        QCOMPARE(hello.value("heartbeat_ms").toInt(), 1000);
        QVERIFY(hello.value("fields").toArray().contains(QJsonValue("press_hpa")));
        const QJsonObject beat = parse(TelemetryV1::heartbeat(kNow, kSession, 5.0, 120, 2, 3));
        QCOMPARE(beat.value("rate_hz").toDouble(), 5.0);
        QCOMPARE(beat.value("last_sample_age_ms").toInt(), 120);
        QCOMPARE(beat.value("dropped").toInt(), 3);
        const QJsonObject idle = parse(TelemetryV1::heartbeat(kNow, QString(), 0.0, -1, 0, 0));
        QVERIFY(idle.value("session").isNull());
        QVERIFY(idle.value("last_sample_age_ms").isNull());
    }

    // Referencia compartida con la prueba Python del contrato.
    void referenceMessagesAreUnchanged()
    {
        QByteArray actual;
        for (const QByteArray& m : referenceMessages())
            actual += m;
        if (qEnvironmentVariable("BUHO_RECORD_CONTRACT") == "1") {
            QFile out(kFixture);
            QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
            out.write(actual);
            QSKIP("Referencia grabada en tests/fixtures/contract_v1/messages.jsonl");
        }
        QFile in(kFixture);
        QVERIFY2(in.open(QIODevice::ReadOnly), "falta la referencia: grabar con BUHO_RECORD_CONTRACT=1");
        QByteArray expected = in.readAll();
        expected.replace("\r\n", "\n");
        QCOMPARE(actual, expected);
    }
};

QTEST_GUILESS_MAIN(TestTelemetryV1)
#include "tst_telemetry_v1.moc"
