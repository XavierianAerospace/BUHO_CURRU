// Parser estricto de la trama serie (Source_Files/data/TelemetryParser.cpp) — Etapa 1, DAT-08.
#include "BuhoTestSupport.h"
#include "core/telemetry/TelemetryParser.h"

#include <QtTest>

#include <cmath>

using namespace buho_test;

Q_DECLARE_METATYPE(ParseStatus)

class TestParser : public QObject
{
    Q_OBJECT

private slots:
    void fullFrameIsParsedExactly()
    {
        SensorData s;
        const ParseResult r = parseTelemetryLine(frame17() + "\r\n", s);
        QCOMPARE(r.status, ParseStatus::Ok);
        QCOMPARE(s.latitude, 4.62834567);
        QCOMPARE(s.longitude, -74.06412345);
        QCOMPARE(QString::fromStdString(s.date), QString("2001-02-03"));
        QCOMPARE(QString::fromStdString(s.utc_time), QString("04:05:06.000"));
        QCOMPARE(s.secs, 1.0f);
        QCOMPARE(s.satellites, 9);
        QCOMPARE(s.Pitch, -2.25f);
        QCOMPARE(s.AltDiff, 123.45f);
        QCOMPARE(s.pressure, 752.0f);
        QCOMPARE(s.temperature, 18.0f);
    }

    // 15 campos (firmware sin barómetro): presión y temperatura quedan "sin dato".
    void frameWith15FieldsHasNoPressure()
    {
        SensorData s;
        QCOMPARE(parseTelemetryLine(firstFields(frame17(), 15), s).status, ParseStatus::Ok);
        QVERIFY(std::isnan(s.pressure));
        QVERIFY(std::isnan(s.temperature));
        QCOMPARE(s.AltDiff, 123.45f);
    }

    // 16 campos: como antes, el campo 16 suelto se ignora (presión/temperatura ausentes).
    void frameWith16FieldsIgnoresTheExtraOne()
    {
        SensorData s;
        QCOMPARE(parseTelemetryLine(firstFields(frame17(), 16), s).status, ParseStatus::Ok);
        QVERIFY(std::isnan(s.pressure));
    }

    void extraFieldsAreIgnored()
    {
        SensorData s;
        QCOMPARE(parseTelemetryLine(frame17() + ",99,98", s).status, ParseStatus::Ok);
        QCOMPARE(s.temperature, 18.0f);
    }

    // Presión/temperatura vacías en una trama de 17 campos: ausentes, no error.
    void blankOptionalFieldsAreAbsent()
    {
        SensorData s;
        const QByteArray line = firstFields(frame17(), 15) + ",,";
        QCOMPARE(parseTelemetryLine(line, s).status, ParseStatus::Ok);
        QVERIFY(std::isnan(s.pressure) && std::isnan(s.temperature));
    }

    // E7/DAT-08 invertida: un campo ilegible rechaza la línea; nunca se convierte en 0.
    void unreadableFieldRejectsTheLine_data()
    {
        QTest::addColumn<int>("field");
        QTest::addColumn<QByteArray>("value");
        QTest::newRow("latitud 4.6X83") << 0 << QByteArray("4.6X83");
        QTest::newRow("longitud vacía") << 1 << QByteArray("");
        QTest::newRow("segundos abc") << 4 << QByteArray("abc");
        QTest::newRow("satélites 9.5") << 5 << QByteArray("9.5");
        QTest::newRow("roll nan") << 7 << QByteArray("nan");
        QTest::newRow("yaw inf") << 9 << QByteArray("inf");
        QTest::newRow("servo 1e999") << 10 << QByteArray("1e999");
        QTest::newRow("AltDiff 12..3") << 14 << QByteArray("12..3");
        QTest::newRow("presión 7x2") << 15 << QByteArray("7x2");
        QTest::newRow("temperatura --") << 16 << QByteArray("--");
    }
    void unreadableFieldRejectsTheLine()
    {
        QFETCH(int, field);
        QFETCH(QByteArray, value);
        QList<QByteArray> fields = frame17().split(',');
        fields[field] = value;
        SensorData s = sample();
        const SensorData before = s;
        const ParseResult r = parseTelemetryLine(fields.join(','), s);
        QCOMPARE(r.status, ParseStatus::ParseError);
        QCOMPARE(r.badField, field);
        QCOMPARE(s.latitude, before.latitude);   // `out` no se toca si la línea se rechaza
    }

    void satellitesAsDecimalIntegerAreAccepted()
    {
        QList<QByteArray> fields = frame17().split(',');
        fields[5] = "9.0";
        SensorData s;
        QCOMPARE(parseTelemetryLine(fields.join(','), s).status, ParseStatus::Ok);
        QCOMPARE(s.satellites, 9);
    }

    void emptyAndShortLinesAreClassified_data()
    {
        QTest::addColumn<QByteArray>("line");
        QTest::addColumn<ParseStatus>("expected");
        QTest::newRow("vacía") << QByteArray("") << ParseStatus::Empty;
        QTest::newRow("solo CRLF") << QByteArray("\r\n") << ParseStatus::Empty;
        QTest::newRow("3 campos") << QByteArray("4.6283,-74.064,2026-11-20") << ParseStatus::Incomplete;
        QTest::newRow("14 campos") << firstFields(frame17(), 14) << ParseStatus::Incomplete;
    }
    void emptyAndShortLinesAreClassified()
    {
        QFETCH(QByteArray, line);
        QFETCH(ParseStatus, expected);
        SensorData s;
        QCOMPARE(parseTelemetryLine(line, s).status, expected);
    }

    void spacesAroundFieldsAreTolerated()
    {
        QList<QByteArray> fields = frame17().split(',');
        for (QByteArray& f : fields)
            f = " " + f + " ";
        SensorData s;
        QCOMPARE(parseTelemetryLine(fields.join(','), s).status, ParseStatus::Ok);
        QCOMPARE(s.latitude, 4.62834567);
        QCOMPARE(QString::fromStdString(s.date), QString("2001-02-03"));
    }

    // El parser solo escribe mediciones: la secuencia y los tiempos de recepción
    // los asigna SensorManager.
    void receptionMetadataIsNotTouched()
    {
        SensorData s;
        s.seq = 42;
        s.rxUtcMs = 1234;
        s.rxMonoNs = 5678;
        QCOMPARE(parseTelemetryLine(frame17(), s).status, ParseStatus::Ok);
        QCOMPARE(s.seq, uint64_t(42));
        QCOMPARE(s.rxUtcMs, int64_t(1234));
        QCOMPARE(s.rxMonoNs, int64_t(5678));
    }

    // ARQ-06 (Etapa 2): el prefijo de emisor se normaliza en el parser del dominio
    // (antes solo en la vista 2D y en Python; el parser C++ rompía la latitud).
    void senderPrefixIsStripped_data()
    {
        QTest::addColumn<QByteArray>("prefix");
        QTest::newRow("#ID:") << QByteArray("#ID:");
        QTest::newRow("BUHO: con espacio") << QByteArray("BUHO: ");
    }
    void senderPrefixIsStripped()
    {
        QFETCH(QByteArray, prefix);
        SensorData s;
        QCOMPARE(parseTelemetryLine(prefix + frame17(), s).status, ParseStatus::Ok);
        QCOMPARE(s.latitude, 4.62834567);
        QCOMPARE(QString::fromStdString(s.utc_time), QString("04:05:06.000"));   // los ':' de la hora no se tocan
    }

    void statusNamesMatchRawLog()
    {
        QCOMPARE(QString(parseStatusName(ParseStatus::Ok)), QString("ok"));
        QCOMPARE(QString(parseStatusName(ParseStatus::Empty)), QString("empty"));
        QCOMPARE(QString(parseStatusName(ParseStatus::Incomplete)), QString("incomplete"));
        QCOMPARE(QString(parseStatusName(ParseStatus::ParseError)), QString("parse_error"));
    }
};

QTEST_GUILESS_MAIN(TestParser)
#include "tst_parser.moc"
