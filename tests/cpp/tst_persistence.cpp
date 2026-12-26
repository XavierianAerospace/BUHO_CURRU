// Persistencia (Source_Files/data/SessionWriter.cpp, TelemetryCsv.cpp) — Etapa 1.
//
// Antes (Etapa 0) estas pruebas fijaban: CSV de sesión con 3 decimales y la hora
// del PC (E5), raw con 6 cifras significativas y processed sin encabezado (E6),
// archivo vacío en disco hasta el cierre (DAT-03) y grabación con una línea no
// CSV al principio (DAT-11). Ahora exigen lo contrario.
#include "BuhoTestSupport.h"
#include "infrastructure/storage/SessionWriter.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QRegularExpression>
#include <QTemporaryFile>
#include <QtTest>

#include <cmath>

using namespace buho_test;

namespace {

const QDateTime kStart = QDateTime::fromString("2026-11-21T15:30:12.345Z", Qt::ISODateWithMs);

QString samplesHeader() { return QString::fromLatin1(TelemetryCsv::kSamplesHeader); }

} // namespace

class TestPersistence : public QObject
{
    Q_OBJECT

private slots:
    void oversizedCsvRowIsDiscardedWithoutAcceptingItsTail()
    {
        QTemporaryFile file;
        QVERIFY(file.open());
        const QByteArray row = QByteArray::fromStdString(TelemetryCsv::formatSample(sample()));
        file.write(QByteArray(TelemetryCsv::kSamplesHeader) + '\n');
        file.write(QByteArray(TelemetryCsv::Reader::kMaxLineBytes * 2, 'x') + row + '\n');
        file.write(row + '\n');
        const QString path = file.fileName();
        file.close();

        TelemetryCsv::Reader reader;
        QVERIFY(reader.open(path));
        SensorData data;
        int chunksLeft = 1;
        QCOMPARE(reader.nextWithin(data, chunksLeft), TelemetryCsv::Reader::ReadStatus::Yield);
        QCOMPARE(reader.skippedLines(), 1);
        QVERIFY(reader.next(data));
        QCOMPARE(data.latitude, sample().latitude);
        QVERIFY(!reader.next(data));
        QCOMPARE(reader.skippedLines(), 1);
    }

    // Una sesión es una carpeta con raw.log y samples.csv bajo <datos>/sessions.
    void sessionFolderLayout()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(kStart));
        QCOMPARE(w.directory(), ws.dataDir() + "/sessions/2026-11-21T153012Z");
        QCOMPARE(w.samplesPath(), w.directory() + "/samples.csv");
        QCOMPARE(w.rawLogPath(), w.directory() + "/raw.log");
        w.close();
        QCOMPARE(readLines(w.samplesPath()), QStringList{samplesHeader()});
        QCOMPARE(readLines(w.rawLogPath()), QStringList{QString::fromLatin1(TelemetryCsv::kRawLogHeader)});
        QVERIFY(!QFileInfo::exists(ws.work() + "/../data/clean_session"));   // nada relativo al CWD
    }

    void sameStartTimeGetsAUniqueFolder()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter a, b;
        QVERIFY(a.openSession(kStart));
        QVERIFY(b.openSession(kStart));
        QCOMPARE(b.directory(), a.directory() + "_2");
    }

    // E5 invertida — DAT-02/DAT-09: precisión completa, fecha/hora GPS de cada
    // muestra y hora de recepción del PC en columnas propias.
    void samplesKeepFullPrecisionAndBothClocks()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(kStart));
        SensorData d = sample(5);
        d.Roll = 1.234567f;
        w.writeSample(d);
        w.close();
        const QStringList lines = readLines(w.samplesPath());
        QCOMPARE(lines.size(), 2);
        QCOMPARE(column(lines, 1, "seq"), QString("6"));
        QCOMPARE(column(lines, 1, "lat"), QString("4.62834567"));
        QCOMPARE(column(lines, 1, "lon"), QString("-74.06412345"));
        QCOMPARE(column(lines, 1, "gps_date"), QString("2001-02-03"));
        QCOMPARE(column(lines, 1, "gps_time"), QString("04:05:06.000"));
        QCOMPARE(column(lines, 1, "t_rel_s"), QString("1"));
        QCOMPARE(column(lines, 1, "roll"), QString("1.234567"));
        QCOMPARE(column(lines, 1, "press_hpa"), QString("752"));
        QVERIFY(QRegularExpression("^\\d{4}-\\d{2}-\\d{2}T\\d{2}:\\d{2}:\\d{2}\\.\\d{3}Z$")
                    .match(column(lines, 1, "t_rx_utc")).hasMatch());
        QCOMPARE(column(lines, 1, "t_rx_mono_ns"), QString("1000000000"));
        QCOMPARE(column(lines, 1, "invalid"), QString());
    }

    // DAT-04: el valor inválido se guarda tal cual, con su nombre en la columna
    // invalid; un dato ausente queda vacío; los atípicos, en suspect.
    void flagsAndMissingValuesArePersisted()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(kStart));
        SensorData d = sample();
        d.latitude = 95.0;
        d.invalidMask = fieldBit(SensorField::Latitude);
        d.suspectMask = fieldBit(SensorField::AltDiff) | fieldBit(SensorField::Yaw);
        d.pressure = SensorData::kNaNf;
        w.writeSample(d);
        w.close();
        const QStringList lines = readLines(w.samplesPath());
        QCOMPARE(column(lines, 1, "lat"), QString("95"));
        QCOMPARE(column(lines, 1, "invalid"), QString("lat"));
        QCOMPARE(column(lines, 1, "suspect"), QString("yaw|alt_rel_m"));
        QCOMPARE(column(lines, 1, "press_hpa"), QString());
    }

    // Escribir y releer conserva valores, banderas y tiempos (ida y vuelta).
    void samplesRoundTripThroughTheReader()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(kStart));
        SensorData a = sample(1);
        SensorData b = sample(2);
        b.latitude = 95.0;
        b.invalidMask = fieldBit(SensorField::Latitude);
        b.suspectMask = fieldBit(SensorField::Roll);
        b.temperature = SensorData::kNaNf;
        b.date = "2001,02";   // obliga a entrecomillar
        w.writeSample(a);
        w.writeSample(b);
        w.close();

        const TelemetryCsv::ReadResult r = TelemetryCsv::readFile(w.samplesPath());
        QCOMPARE(r.format, TelemetryCsv::Format::SamplesV1);
        QCOMPARE(int(r.rows.size()), 2);
        QCOMPARE(r.rows[0].latitude, a.latitude);
        QCOMPARE(r.rows[0].longitude, a.longitude);
        QCOMPARE(r.rows[0].seq, a.seq);
        QCOMPARE(r.rows[0].rxUtcMs, a.rxUtcMs);
        QCOMPARE(r.rows[0].rxMonoNs, a.rxMonoNs);
        QCOMPARE(r.rows[1].latitude, 95.0);
        QCOMPARE(r.rows[1].invalidMask, b.invalidMask);
        QCOMPARE(r.rows[1].suspectMask, b.suspectMask);
        QVERIFY(std::isnan(r.rows[1].temperature));
        QCOMPARE(QString::fromStdString(r.rows[1].date), QString("2001,02"));
    }

    // DAT-15 (Etapa 3): la columna quality guarda el motivo de cada marca, y se
    // relee igual.
    void qualityReasonsRoundTrip()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(kStart));
        SensorData d = sample(3);
        d.latitude = 95.0;
        d.invalidMask = fieldBit(SensorField::Latitude);
        d.noFixMask = fieldBit(SensorField::Longitude);
        d.rateMask = fieldBit(SensorField::Yaw) | fieldBit(SensorField::AltDiff);
        d.spikeMask = fieldBit(SensorField::AltDiff);
        d.suspectMask = d.rateMask | d.spikeMask | d.noFixMask;
        w.writeSample(d);
        w.close();
        const QStringList lines = readLines(w.samplesPath());
        QCOMPARE(column(lines, 1, "invalid"), QString("lat"));
        QCOMPARE(column(lines, 1, "suspect"), QString("lon|yaw|alt_rel_m"));
        QCOMPARE(column(lines, 1, "quality"),
                 QString("lat:out_of_range|lon:no_fix|yaw:rate_exceeded|alt_rel_m:rate_exceeded|alt_rel_m:spike"));

        const TelemetryCsv::ReadResult r = TelemetryCsv::readFile(w.samplesPath());
        QCOMPARE(int(r.rows.size()), 1);
        QCOMPARE(r.rows[0].invalidMask, d.invalidMask);
        QCOMPARE(r.rows[0].rateMask, d.rateMask);
        QCOMPARE(r.rows[0].spikeMask, d.spikeMask);
        QCOMPARE(r.rows[0].noFixMask, d.noFixMask);
        QCOMPARE(r.rows[0].suspectMask, d.suspectMask);
    }

    // Los samples.csv de las Etapas 1 y 2 (sin columna quality) se siguen
    // leyendo; sus dudosos no tienen motivo. Un motivo desconocido (de una
    // versión posterior) se conserva como dudoso.
    void samplesWithoutQualityColumnStillRead()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const QString path = ws.path("etapa2.csv");
        writeFile(path,
                  "seq,t_rx_utc,t_rx_mono_ns,gps_date,gps_time,t_rel_s,lat,lon,sats,hdop,roll,pitch,yaw,"
                  "servo1,servo2,servo3,servo4,alt_rel_m,press_hpa,temp_c,invalid,suspect\n"
                  "1,2026-11-21T15:30:12.345Z,5,2001-02-03,04:05:06.000,0,4.6,-74.1,9,0.9,1,1,10,45,45,45,45,"
                  "0,752,18,,yaw\n");
        const TelemetryCsv::ReadResult old = TelemetryCsv::readFile(path);
        QCOMPARE(old.format, TelemetryCsv::Format::SamplesV1);
        QCOMPARE(int(old.rows.size()), 1);
        QCOMPARE(old.rows[0].suspectMask, fieldBit(SensorField::Yaw));
        QCOMPARE(old.rows[0].rateMask | old.rows[0].spikeMask | old.rows[0].noFixMask, 0u);
        // Al reescribirla, el dudoso sin motivo queda como «suspect».
        QCOMPARE(QString::fromStdString(TelemetryCsv::formatSample(old.rows[0])).trimmed().section(',', -1),
                 QString("yaw:suspect"));

        const QString future = ws.path("futuro.csv");
        writeFile(future, samplesHeader().toUtf8() + "\n"
                  "1,2026-11-21T15:30:12.345Z,5,,,,4.6,-74.1,9,0.9,1,1,10,45,45,45,45,0,752,18,,,"
                  "temp_c:drift|campo:spike\n");
        const TelemetryCsv::ReadResult next = TelemetryCsv::readFile(future);
        QCOMPARE(int(next.rows.size()), 1);
        QCOMPARE(next.rows[0].suspectMask, fieldBit(SensorField::Temperature));
    }

    // DAT-18 (Etapa 3): manifest.json describe la sesión desde que se abre
    // ("open") y, al cerrarla, su fin y lo que contiene ("closed").
    void manifestDescribesTheSession()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter::Manifest m;
        m.source = QJsonObject{{"kind", "serial"}, {"port", "COM7"}, {"baud", 57600}};
        m.operatorName = "Operador de prueba";
        SessionWriter w;
        QVERIFY(w.openSession(kStart, m));
        QVERIFY(QFileInfo::exists(w.directory() + "/events.jsonl"));
        const QJsonObject open = readJsonObject(w.directory() + "/manifest.json");
        QCOMPARE(open.value("schema").toString(), QString("buho-session-manifest"));
        QCOMPARE(open.value("schema_version").toInt(), 1);
        QCOMPARE(open.value("state").toString(), QString("open"));
        QCOMPARE(open.value("kind").toString(), QString("live"));
        QCOMPARE(open.value("session_id").toString(), w.sessionId());
        QVERIFY(QRegularExpression("^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$")
                    .match(w.sessionId()).hasMatch());
        QCOMPARE(open.value("started_utc").toString(), QString("2026-11-21T15:30:12.345Z"));
        QVERIFY(open.value("ended_utc").isNull());
        QCOMPARE(open.value("source").toObject(), m.source);
        QCOMPARE(open.value("operator").toString(), m.operatorName);
        QCOMPARE(open.value("app").toObject().value("name").toString(), QString("BUHO_CURRU"));
        const QJsonObject files = open.value("files").toObject();
        QCOMPARE(files.value("raw").toObject().value("name").toString(), QString("raw.log"));
        QCOMPARE(files.value("samples").toObject().value("format").toString(), QString("buho-samples"));
        QCOMPARE(files.value("events").toObject().value("version").toInt(), 1);
        const QJsonObject quality = open.value("quality").toObject();
        QCOMPARE(quality.value("algorithm").toInt(), QualityRules::kAlgorithmVersion);
        QCOMPARE(quality.value("sha256").toString(), QualityRules().sha256());
        QCOMPARE(quality.value("rules").toObject(), QualityRules().toJson());

        w.writeRaw(1, kStart.toMSecsSinceEpoch(), 10, "ok", "a");
        w.writeRaw(2, kStart.toMSecsSinceEpoch(), 20, "parse_error", "b");
        w.writeRaw(3, kStart.toMSecsSinceEpoch(), 30, "ok", "c");
        w.writeSample(sample(1));
        w.writeEvent(kStart.toMSecsSinceEpoch(), 15, "receiving", QJsonObject{{"enabled", false}});
        w.close(kStart.addSecs(90));
        const QJsonObject closed = readJsonObject(w.directory() + "/manifest.json");
        QCOMPARE(closed.value("state").toString(), QString("closed"));
        QCOMPARE(closed.value("ended_utc").toString(), QString("2026-11-21T15:31:42.345Z"));
        QCOMPARE(closed.value("session_id").toString(), open.value("session_id").toString());
        const QJsonObject counts = closed.value("counts").toObject();
        QCOMPARE(counts.value("raw_lines").toInt(), 3);
        QCOMPARE(counts.value("raw_status").toObject(), (QJsonObject{{"ok", 2}, {"parse_error", 1}}));
        QCOMPARE(counts.value("samples").toInt(), 1);
        QCOMPARE(counts.value("events").toInt(), 1);
        w.close();   // un segundo cierre no reescribe el manifiesto
        QCOMPARE(readJsonObject(w.directory() + "/manifest.json"), closed);
    }

    // events.jsonl: un objeto JSON por línea con secuencia, hora UTC, reloj
    // monótono y tipo; los datos del evento no pueden pisar esos campos.
    void eventsAreJsonLines()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(kStart));
        w.writeEvent(kStart.toMSecsSinceEpoch(), 5, "session_opened", QJsonObject{{"port", "COM3"}});
        w.writeEvent(kStart.toMSecsSinceEpoch() + 1500, 1500000000, "link",
                     QJsonObject{{"state", "open"}, {"type", "otro"}, {"seq", 99}});
        w.close();
        const QList<QJsonObject> events = readJsonLines(w.directory() + "/events.jsonl");
        QCOMPARE(events.size(), 2);
        QCOMPARE(events[0].value("seq").toInt(), 1);
        QCOMPARE(events[0].value("type").toString(), QString("session_opened"));
        QCOMPARE(events[0].value("t_utc").toString(), QString("2026-11-21T15:30:12.345Z"));
        QCOMPARE(events[0].value("t_mono_ns").toInteger(), qint64(5));
        QCOMPARE(events[0].value("port").toString(), QString("COM3"));
        QCOMPARE(events[1].value("seq").toInt(), 2);
        QCOMPARE(events[1].value("type").toString(), QString("link"));
        QCOMPARE(events[1].value("t_mono_ns").toInteger(), qint64(1500000000));
    }

    // Las grabaciones no tienen manifiesto propio (los eventos de la sesión las
    // anotan); una sesión en una carpeta concreta nunca sobrescribe otra.
    void recordingsHaveNoManifestAndSessionsAreNeverOverwritten()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter rec;
        QVERIFY(rec.openRecording(kStart));
        rec.close();
        QVERIFY(rec.sessionId().isEmpty());
        QCOMPARE(filesIn(ws.dataDir() + "/recordings", "*.json").size(), 0);

        SessionWriter w;
        QString error;
        QVERIFY(w.openSessionAt(ws.path("convertida"), kStart, SessionWriter::Manifest{}, &error));
        w.close();
        QVERIFY(!w.openSessionAt(ws.path("convertida"), kStart, SessionWriter::Manifest{}, &error));
        QVERIFY(error.contains("no se sobrescribe"));
        QCOMPARE(readJsonObject(ws.path("convertida/manifest.json")).value("state").toString(), QString("closed"));
    }

    // DAT-07: raw.log guarda cada línea con sus bytes exactos (escape reversible).
    void rawLogKeepsExactBytes()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(kStart));
        const QByteArray weird = QByteArray("4.6X83,\tA\\B,") + char(0x01) + char(0xC3) + char(0xA9) + "\r";
        w.writeRaw(7, kStart.toMSecsSinceEpoch(), 123, "parse_error", weird);
        w.close();
        const QStringList lines = readLines(w.rawLogPath());
        QCOMPARE(lines.size(), 2);
        const QStringList cols = lines[1].split('\t');
        QCOMPARE(cols.size(), 5);
        QCOMPARE(cols[0], QString("7"));
        QCOMPARE(cols[1], QString("2026-11-21T15:30:12.345Z"));
        QCOMPARE(cols[2], QString("123"));
        QCOMPARE(cols[3], QString("parse_error"));
        QCOMPARE(cols[4], QString("4.6X83,\\tA\\\\B,\\x01\\xC3\\xA9\\r"));
        QCOMPARE(TelemetryCsv::unescapeRaw(cols[4].toStdString()), weird);
    }

    // DAT-03 invertida: tras flush() los datos están en disco sin cerrar el archivo.
    void flushPutsDataOnDisk()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(kStart));
        for (int i = 0; i < 3; ++i)
            w.writeSample(sample(i));
        w.flush();
        QCOMPARE(readLines(w.samplesPath()).size(), 4);
        w.close();
    }

    void closeLeavesCompleteFiles()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QString path;
        {
            SessionWriter w;
            QVERIFY(w.openSession(kStart));
            for (int i = 0; i < 100; ++i)
                w.writeSample(sample(i));
            path = w.samplesPath();
        }   // destructor = close()
        QCOMPARE(readLines(path).size(), 101);
    }

    // Grabación (REC): mismo formato que samples.csv, sin línea previa no CSV (DAT-11).
    void recordingUsesTheSamplesFormat()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter rec;
        QVERIFY(rec.openRecording(kStart));
        QCOMPARE(rec.samplesPath(), ws.dataDir() + "/recordings/rec_2026-11-21T153012Z.csv");
        QVERIFY(rec.rawLogPath().isEmpty());
        rec.writeSample(sample());
        rec.close();
        const QStringList lines = readLines(rec.samplesPath());
        QCOMPARE(lines.value(0), samplesHeader());
        QCOMPARE(TelemetryCsv::readFile(rec.samplesPath()).rows.size(), size_t(1));
    }

    // errores_sensores.csv: acumulativo, mismo encabezado de siempre, valores completos.
    void errorLogIsCumulative()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        for (int session = 0; session < 2; ++session) {
            SessionWriter w;
            QVERIFY(w.openSession(kStart));
            SensorData bad = sample();
            bad.latitude = 95.123456789;
            w.writeError(bad, "Latitud ");
        }
        const QStringList lines = readLines(ws.dataDir() + "/errores_sensores.csv");
        QCOMPARE(lines.size(), 3);
        QCOMPARE(lines[0], QString::fromUtf8(TelemetryCsv::kErrorLogHeader));
        QCOMPARE(lines[1], QString("95.123456789,-74.06412345,2001-02-03,04:05:06.000,9,0.9,Latitud "));
    }

    // "Ver antiguos" sigue leyendo los formatos anteriores a la Etapa 1.
    void legacyCleanSessionIsReadable()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QFile f(ws.path("clean_session_legacy.csv"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("Hora,Latitud,Longitud,Fecha,Hora,Segundos,Sat\xC3\xA9lites,HDOP,Roll,Pitch,Yaw,"
                "Servo1,Servo2,Servo3,Servo4,AltDiff,Presi\xC3\xB3n,Temperatura\n"
                "0.000,4.628,-74.064,2026-11-20,23:45:10.248,0.000,9,0.900,1.000,1.000,10.000,"
                "45.000,45.000,45.000,45.000,0.000,752.000,18.000\n");
        f.close();
        const TelemetryCsv::ReadResult r = TelemetryCsv::readFile(f.fileName());
        QCOMPARE(r.format, TelemetryCsv::Format::LegacyCleanSession);
        QCOMPARE(int(r.rows.size()), 1);
        QCOMPARE(r.rows[0].latitude, 4.628);
        QCOMPARE(r.rows[0].pressure, 752.0f);
    }

    void legacyRecordingIsReadable()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QFile f(ws.path("rec_legacy.csv"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("Tiempo de grabaci\xC3\xB3n: 00:01:30\n"
                "Latitud,Longitud,Fecha,Hora,Segundos,Sat\xC3\xA9lites,HDOP,Roll,Pitch,Yaw,Servo1,"
                "Servo2,Servo3,Servo4,AltDiff,Presi\xC3\xB3n,Temperatura\n"
                "4.62835,-74.0641,2001-02-03,04:05:06.000,0,9,0.9,1,1,10,45,45,45,45,0,752,18\n");
        f.close();
        const TelemetryCsv::ReadResult r = TelemetryCsv::readFile(f.fileName());
        QCOMPARE(r.format, TelemetryCsv::Format::Legacy17);
        QCOMPARE(int(r.rows.size()), 1);
        QCOMPARE(r.rows[0].longitude, -74.0641);
    }

    // Fixtures heredadas de build/Source_Py: con y sin encabezado, 1.888 filas.
    void legacySimulatorFilesAreReadable_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("raw_telemetry.csv") << "raw_telemetry.csv";
        QTest::newRow("processed_telemetry.csv (sin encabezado)") << "processed_telemetry.csv";
    }
    void legacySimulatorFilesAreReadable()
    {
        QFETCH(QString, name);
        const TelemetryCsv::ReadResult r =
            TelemetryCsv::readFile(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/") + name);
        QCOMPARE(r.format, TelemetryCsv::Format::Legacy17);
        QCOMPARE(int(r.rows.size()), 1888);
        QCOMPARE(r.skippedLines, 0);
        QCOMPARE(r.rows[0].latitude, 4.65);
        QCOMPARE(r.rows[0].longitude, -69.1);
    }

    void unknownFormatIsReported()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QFile f(ws.path("otra_cosa.csv"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("a,b,c\n1,2,3\n");
        f.close();
        const TelemetryCsv::ReadResult r = TelemetryCsv::readFile(f.fileName());
        QCOMPARE(r.format, TelemetryCsv::Format::Unknown);
        QVERIFY(r.rows.empty());
        QVERIFY(!r.error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestPersistence)
#include "tst_persistence.moc"
