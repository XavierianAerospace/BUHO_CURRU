// Herramientas de sesión (Etapa 3): reproceso determinista, conversor de
// formatos anteriores y exportación (ADR-0004; TC-REG-02, DAT-14, DAT-18).
//
// El criterio de finalización de la Etapa 3 es «reproceso determinista
// verificado en CI»: una sesión grabada por la adquisición REAL (con el doble de
// SerialReader) se reprocesa desde su raw.log con las reglas de su manifiesto y
// samples.csv tiene que salir idéntico byte a byte. La sesión mezcla todo lo que
// puede pasar: tramas de 15 y 17 campos, valores fuera de rango, picos, saltos de
// tasa, posición sin fix, líneas vacías, cortas e ilegibles, recepción
// desactivada (ignored) y una línea demasiado larga (overlong).
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "AcquisitionWorker.h"
#include "core/config/AppConfig.h"
#include "infrastructure/serial/SerialReader.h"
#include "infrastructure/storage/SessionTools.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QJsonArray>
#include <QProcess>
#include <QtTest>

#include <cmath>
#include <cstring>

using namespace buho_test;

namespace {

// Trama de 17 campos con los valores dados.
QByteArray frame(double lat, double lon, int sats, double alt, double yaw, double temp, int fields = 17)
{
    QStringList v = {QString::number(lat, 'f', 8), QString::number(lon, 'f', 8), "2001-02-03", "04:05:06.000",
                     "1.00", QString::number(sats), "0.90", "1.50", "-2.25", QString::number(yaw, 'f', 2),
                     "45.00", "0.00", "180.00", "45.00", QString::number(alt, 'f', 2), "752.00",
                     QString::number(temp, 'f', 2)};
    return v.mid(0, fields).join(',').toUtf8();
}

// Graba una sesión variada con la adquisición real y devuelve su carpeta.
QString recordVariedSession(const QualityRules& rules = QualityRules())
{
    TelemetryBus bus;
    AcquisitionWorker worker(&bus);
    worker.setQualityRules(rules);
    worker.setSessionOperator("Prueba de reproceso");
    double alt = 0;
    double yaw = 350;
    for (int i = 0; i < 400; ++i) {
        alt += 0.7;
        yaw = std::fmod(yaw + 1.3, 360.0);
        const double temp = 18.0 + 0.01 * (i % 7);
        const int sats = (i / 50) % 3 == 0 ? 3 : 9;   // tramos sin fix
        QByteArray line;
        switch (i % 37) {
        case 5: line = frame(95.0, -74.1, sats, alt, yaw, temp); break;            // latitud imposible
        case 11: line = frame(4.6, -74.1, sats, alt + 400.0, yaw, temp); break;   // pico de altitud
        case 17: line = frame(4.6, -74.1, sats, alt, yaw, temp, 15); break;        // sin presión ni temperatura
        case 23: line = "4.6,-74.1,2001-02-03"; break;                             // incompleta
        case 29: line = frame(4.6, -74.1, sats, alt, yaw, temp).replace("752.00", "75x.00"); break;  // ilegible
        case 31: line = ""; break;                                                 // vacía
        default: line = frame(4.6 + 1e-6 * i, -74.1 - 1e-6 * i, sats, alt, yaw, temp); break;
        }
        worker.processRawData(line + (i % 2 ? "\r\n" : "\n"));
        if (i == 200)
            worker.setReceivingEnabled(false);
        if (i == 220)
            worker.setReceivingEnabled(true);
        if (i == 300 && lastSerialReader())
            emit lastSerialReader()->lineTooLong(QByteArray(1024, 'x'));
    }
    const QString dir = worker.sessionDirectory();
    worker.shutdown();
    return dir;
}

QByteArray bytes(const QString& path)
{
    return readAll(path);
}

bool sameBits(double a, double b)
{
    return std::memcmp(&a, &b, sizeof a) == 0 || (std::isnan(a) && std::isnan(b));
}

QString toolPath() { return QStringLiteral(BUHO_DATA_TOOL); }

int runTool(const QStringList& args, QString* output = nullptr)
{
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(toolPath(), args);
    if (!p.waitForFinished(60000))
        return -1;
    if (output)
        *output = QString::fromUtf8(p.readAll());
    return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
}

} // namespace

class TestSessionTools : public QObject
{
    Q_OBJECT

private slots:
    void init() { resetProbes(); }

    // TC-REG-02: mismo raw.log + mismas reglas = mismo samples.csv (y el mismo raw.log).
    void reprocessingReproducesTheLiveSession()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const QString live = recordVariedSession();
        const QJsonObject manifest = readJsonObject(live + "/manifest.json");
        QCOMPARE(manifest.value("state").toString(), QString("closed"));
        const QJsonObject status = manifest.value("counts").toObject().value("raw_status").toObject();
        for (const char* s : {"ok", "empty", "incomplete", "parse_error", "ignored", "overlong"})
            QVERIFY2(status.value(s).toInt() > 0, s);   // la sesión cubre todos los estados

        QStringList warnings;
        const QualityRules rules = SessionTools::manifestRules(manifest, &warnings);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        const SessionTools::Result r = SessionTools::reprocess(live, rules, ws.path("reproceso"));
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.skipped, 0);
        QCOMPARE(bytes(r.output + "/raw.log"), bytes(live + "/raw.log"));
        const QByteArray original = bytes(live + "/samples.csv");
        QVERIFY(original.count('\n') > 300);
        QVERIFY(original.contains(":spike") && original.contains(":rate_exceeded") && original.contains(":no_fix")
                && original.contains(":out_of_range"));
        QCOMPARE(bytes(r.output + "/samples.csv"), original);

        const QJsonObject derived = readJsonObject(r.output + "/manifest.json");
        QCOMPARE(derived.value("kind").toString(), QString("reprocessed"));
        QCOMPARE(derived.value("state").toString(), QString("closed"));
        QVERIFY(derived.value("session_id").toString() != manifest.value("session_id").toString());
        const QJsonObject source = derived.value("source").toObject();
        QCOMPARE(source.value("session_id").toString(), manifest.value("session_id").toString());
        QCOMPARE(source.value("raw_sha256").toString(), SessionTools::fileSha256(live + "/raw.log"));
        QCOMPARE(derived.value("quality").toObject().value("sha256").toString(),
                 manifest.value("quality").toObject().value("sha256").toString());
        QCOMPARE(derived.value("started_utc").toString(), manifest.value("started_utc").toString());
        QVERIFY(derived.value("files").toObject().value("events").isNull());
        QCOMPARE(derived.value("counts").toObject().value("raw_status").toObject(), status);
    }

    // Las reglas de un perfil guardadas en el manifiesto también se reproducen.
    void reprocessingUsesTheRulesOfTheSession()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        AppConfig config;
        config.applyObject("perfil", QJsonObject{{"quality", QJsonObject{{"spike", QJsonObject{{"k", 2.5}}}}}}, nullptr);
        const QualityRules custom = QualityRules::fromConfig(config);
        const QString live = recordVariedSession(custom);
        const QualityRules stored = SessionTools::manifestRules(SessionTools::readManifest(live), nullptr);
        QCOMPARE(stored.sha256(), custom.sha256());
        const SessionTools::Result same = SessionTools::reprocess(live, stored, ws.path("igual"));
        QVERIFY2(same.ok, qPrintable(same.error));
        QCOMPARE(bytes(same.output + "/samples.csv"), bytes(live + "/samples.csv"));
    }

    // Otras reglas cambian solo las marcas: los valores y los tiempos son los mismos.
    void otherRulesChangeOnlyTheFlags()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const QString live = recordVariedSession();
        AppConfig config;
        config.applyObject("perfil", QJsonObject{{"quality", QJsonObject{{"fields", QJsonObject{
            {"temp_c", QJsonObject{{"range", QJsonArray{-10, 18.02}}}}}}}}}, nullptr);
        const SessionTools::Result r = SessionTools::reprocess(live, QualityRules::fromConfig(config), ws.path("otras"));
        QVERIFY2(r.ok, qPrintable(r.error));
        const QStringList a = readLines(live + "/samples.csv");
        const QStringList b = readLines(r.output + "/samples.csv");
        QCOMPARE(b.size(), a.size());
        int changed = 0;
        for (int i = 1; i < a.size(); ++i) {
            const QStringList ca = a[i].split(','), cb = b[i].split(',');
            QCOMPARE(cb.mid(0, 20), ca.mid(0, 20));   // seq, tiempos y valores
            changed += (ca.mid(20) != cb.mid(20)) ? 1 : 0;
        }
        QVERIFY(changed > 0);
        QCOMPARE(column(b, 1, "invalid").contains("temp_c"), column(b, 1, "temp_c").toDouble() > 18.02);
    }

    // Una sesión de las Etapas 1 y 2 (sin manifiesto) se reprocesa con las reglas
    // por defecto, con aviso; la salida nunca sobrescribe nada.
    void preStage3SessionAndOverwriteProtection()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const QString live = recordVariedSession();
        QVERIFY(QFile::remove(live + "/manifest.json"));
        QStringList warnings;
        const QualityRules rules = SessionTools::manifestRules(SessionTools::readManifest(live), &warnings);
        QCOMPARE(warnings.size(), 1);
        const SessionTools::Result r = SessionTools::reprocess(live, rules, ws.path("sin_manifiesto"));
        QVERIFY2(r.ok, qPrintable(r.error));
        QVERIFY(readJsonObject(r.output + "/manifest.json").value("source").toObject().value("session_id").isNull());
        const SessionTools::Result again = SessionTools::reprocess(live, rules, ws.path("sin_manifiesto"));
        QVERIFY(!again.ok);
        QVERIFY(again.error.contains("no se sobrescribe"));
        QVERIFY(!SessionTools::reprocess(ws.path("no-existe"), rules, ws.path("x")).ok);
    }

    // Compatibilidad: los CSV del simulador anteriores a la Etapa 1 (con y sin
    // encabezado) se convierten en sesiones v1 sin perder ni cambiar un valor.
    void legacyFilesConvertWithoutChangingValues_data()
    {
        QTest::addColumn<QString>("file");
        QTest::newRow("raw_telemetry.csv") << QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv");
        QTest::newRow("processed_telemetry.csv") << QStringLiteral(BUHO_FIXTURES_DIR "/legacy/processed_telemetry.csv");
    }
    void legacyFilesConvertWithoutChangingValues()
    {
        QFETCH(QString, file);
        Workspace ws;
        QVERIFY(ws.isValid());
        const SessionTools::Result r = SessionTools::convertLegacy(file, QualityRules(), ws.path("convertida"));
        QVERIFY2(r.ok, qPrintable(r.error));
        const TelemetryCsv::ReadResult before = TelemetryCsv::readFile(file);
        const TelemetryCsv::ReadResult after = TelemetryCsv::readFile(r.output + "/samples.csv");
        QCOMPARE(after.format, TelemetryCsv::Format::SamplesV1);
        QCOMPARE(after.rows.size(), before.rows.size());
        QCOMPARE(int(after.rows.size()), 1888);
        for (size_t i = 0; i < after.rows.size(); ++i) {
            for (int f = 0; f < int(SensorField::Count); ++f)
                QVERIFY2(sameBits(after.rows[i].stored(SensorField(f)), before.rows[i].stored(SensorField(f))),
                         qPrintable(QString("fila %1, %2").arg(i).arg(SensorData::fieldName(SensorField(f)))));
            QCOMPARE(after.rows[i].date, before.rows[i].date);
            QCOMPARE(after.rows[i].seq, uint64_t(i + 1));
            QCOMPARE(after.rows[i].rxUtcMs, int64_t(0));   // sin hora de recepción
        }
        const QStringList lines = readLines(r.output + "/samples.csv");
        QCOMPARE(column(lines, 1, "t_rx_utc"), QString());
        QCOMPARE(column(lines, 1, "t_rx_mono_ns"), QString());

        const QJsonObject m = readJsonObject(r.output + "/manifest.json");
        QCOMPARE(m.value("kind").toString(), QString("converted"));
        QVERIFY(m.value("files").toObject().value("raw").isNull());
        const QJsonObject source = m.value("source").toObject();
        QCOMPARE(source.value("format").toString(), QString("legacy-17"));
        QCOMPARE(source.value("sha256").toString(), SessionTools::fileSha256(file));
        QCOMPARE(source.value("started_from").toString(), QString("gps"));
        QCOMPARE(m.value("started_utc").toString(), QString("2025-06-24T12:34:56.000Z"));
        QVERIFY(!source.value("notes").toArray().isEmpty());
    }

    // clean_session_*.csv (3 decimales): la nota de precisión queda en el manifiesto.
    void cleanSessionConversionNotesItsPrecision()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const QString file = ws.path("clean_session_2025-06-24_12_34_56_000.csv");
        QVERIFY(writeFile(file,
            "Hora,Latitud,Longitud,Fecha,Hora,Segundos,Satélites,HDOP,Roll,Pitch,Yaw,Servo1,Servo2,Servo3,Servo4,AltDiff,Presión,Temperatura\n"
            "12:34:56,4.650,-74.100,2025-06-24,12:34:56,0.000,9.000,0.900,1.000,1.000,10.000,45.000,45.000,45.000,45.000,3.000,752.000,18.000\n"));
        const SessionTools::Result r = SessionTools::convertLegacy(file, QualityRules(), ws.path("c"));
        QVERIFY2(r.ok, qPrintable(r.error));
        const QJsonObject source = readJsonObject(r.output + "/manifest.json").value("source").toObject();
        QCOMPARE(source.value("format").toString(), QString("legacy-clean-session"));
        QVERIFY(source.value("notes").toArray().last().toString().contains("3 decimales"));
    }

    // Ida y vuelta de precisión: samples.csv conserva cada bit de lat/lon
    // (double) y de los demás campos (float), y la exportación de 17 columnas
    // también (la precisión ya no se pierde al escribir: DAT-02).
    void precisionRoundTrip()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(QDateTime::fromString("2026-11-21T15:30:12.345Z", Qt::ISODateWithMs)));
        std::vector<SensorData> written;
        uint64_t state = 12345;
        const auto next = [&state]() {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            return double(state >> 11) / double(1ULL << 53);
        };
        for (int i = 0; i < 1000; ++i) {
            SensorData d = sample(i);
            d.latitude = -90.0 + 180.0 * next();
            d.longitude = -180.0 + 360.0 * next();
            d.Roll = float(-180.0 + 360.0 * next());
            d.AltDiff = float(-1000.0 + 50000.0 * next());
            d.pressure = float(300.0 + 800.0 * next());
            d.temperature = float(-40.0 + 120.0 * next());
            d.hdop = float(next() * 30.0);
            written.push_back(d);
            w.writeSample(d);
        }
        w.close();
        const TelemetryCsv::ReadResult back = TelemetryCsv::readFile(w.samplesPath());
        QCOMPARE(back.rows.size(), written.size());
        for (size_t i = 0; i < written.size(); ++i)
            for (int f = 0; f < int(SensorField::Count); ++f)
                QVERIFY2(sameBits(back.rows[i].stored(SensorField(f)), written[i].stored(SensorField(f))),
                         qPrintable(QString("fila %1, %2").arg(i).arg(SensorData::fieldName(SensorField(f)))));

        const SessionTools::Result e = SessionTools::exportLegacy17(w.directory(), ws.path("export.csv"), true);
        QVERIFY2(e.ok, qPrintable(e.error));
        const TelemetryCsv::ReadResult legacy = TelemetryCsv::readFile(ws.path("export.csv"));
        QCOMPARE(legacy.format, TelemetryCsv::Format::Legacy17);
        QCOMPARE(legacy.rows.size(), written.size());
        for (size_t i = 0; i < written.size(); ++i)
            for (int f = 0; f < int(SensorField::Count); ++f)
                QVERIFY(sameBits(legacy.rows[i].stored(SensorField(f)), written[i].stored(SensorField(f))));
    }

    // Exportación de 17 columnas: el encabezado de raw_telemetry.csv; sin dato o
    // inválido -> vacío (con --keep-invalid, el valor recibido); nunca sobrescribe.
    void legacyExportFormat()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SessionWriter w;
        QVERIFY(w.openSession(QDateTime::currentDateTimeUtc()));
        SensorData d = sample();
        d.latitude = 95.0;
        d.invalidMask = fieldBit(SensorField::Latitude);
        d.pressure = SensorData::kNaNf;
        w.writeSample(d);
        w.close();
        QVERIFY(SessionTools::exportLegacy17(w.directory(), ws.path("a.csv"), false).ok);
        QVERIFY(SessionTools::exportLegacy17(w.directory(), ws.path("b.csv"), true).ok);
        const QStringList a = readLines(ws.path("a.csv"));
        const QStringList b = readLines(ws.path("b.csv"));
        QCOMPARE(a[0], readLines(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv"))[0]);
        QCOMPARE(a[1], QString(",-74.06412345,2001-02-03,04:05:06.000,0,9,0.9,1,1,10,45,45,45,45,0,,18"));
        QCOMPARE(b[1], QString("95,-74.06412345,2001-02-03,04:05:06.000,0,9,0.9,1,1,10,45,45,45,45,0,,18"));
        const SessionTools::Result again = SessionTools::exportLegacy17(w.directory(), ws.path("a.csv"), false);
        QVERIFY(!again.ok);
        QVERIFY(again.error.contains("no se sobrescribe"));
    }

    // La herramienta de línea de órdenes hace lo mismo que las funciones.
    void commandLineTool()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QVERIFY(QFileInfo::exists(toolPath()));
        const QString live = recordVariedSession();
        QString output;
        QCOMPARE(runTool({"reprocess", live, "--out", ws.path("cli")}, &output), 0);
        QVERIFY2(output.contains("muestras:"), qPrintable(output));
        QCOMPARE(bytes(ws.path("cli/samples.csv")), bytes(live + "/samples.csv"));
        QCOMPARE(runTool({"reprocess", live, "--out", ws.path("cli")}, &output), 1);   // ya existe
        QCOMPARE(runTool({"export", live, "--out", ws.path("cli.csv")}, &output), 0);
        QVERIFY(QFileInfo::exists(ws.path("cli.csv")));
        QCOMPARE(runTool({"convert", QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv"),
                          "--out", ws.path("conv")}, &output), 0);
        QVERIFY(QFileInfo::exists(ws.path("conv/manifest.json")));
        QVERIFY(writeFile(ws.path("reglas.json"), R"({"quality": {"fix": {"minSats": 0}}})"));
        QCOMPARE(runTool({"reprocess", live, "--rules", ws.path("reglas.json"), "--out", ws.path("sinfix")}, &output), 0);
        QVERIFY(!bytes(ws.path("sinfix/samples.csv")).contains(":no_fix"));
        QVERIFY(writeFile(ws.path("malas.json"), R"({"quality": {"spike": {"k": -1}}})"));
        QCOMPARE(runTool({"reprocess", live, "--rules", ws.path("malas.json"), "--out", ws.path("m")}, &output), 1);
        QCOMPARE(runTool({"desconocida", live}, &output), 2);
        QCOMPARE(runTool({"reprocess"}, &output), 2);
    }
};

QTEST_GUILESS_MAIN(TestSessionTools)
#include "tst_session_tools.moc"
