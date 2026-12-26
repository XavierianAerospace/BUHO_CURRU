// AcquisitionWorker (Source_Files/AcquisitionWorker.cpp) — Etapas 1 y 2.
//
// Se compila el trabajador de adquisición REAL con el doble de SerialReader
// (tests/cpp/fakes): no se abre COM3. Aquí se prueba sin hilos (directamente en
// el hilo de la prueba); tst_acquisition_thread prueba la fachada con su hilo.
//
// Defectos fijados en la Etapa 0 que deben seguir corregidos:
//   DAT-08  campo corrupto -> 0; trama corta descartada sin rastro
//   DAT-04  trama de 15 campos -> presión fabricada 1013,25
//   DAT-07  sin bitácora cruda
//   DAT-10  "Reiniciar" publicaba un registro en ceros
//   DAT-02  la reproducción recuperaba lat/lon con 3 decimales y la hora del PC
//   UI-04   cargar una sesión (aunque fallara) dejaba la recepción desactivada
// Etapa 2:
//   COM-05  el puerto se abría una sola vez (200 ms tras arrancar) y una
//           desconexión del USB no se detectaba ni se recuperaba
//   COM-13  líneas sin límite de tamaño
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "AcquisitionWorker.h"
#include "core/config/AppConfig.h"
#include "infrastructure/storage/ReplaySource.h"
#include "infrastructure/storage/SessionWriter.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryFile>
#include <QtTest>

#include <cmath>

using namespace buho_test;

namespace {

QStringList rawLogRows(const AcquisitionWorker& m)
{
    return readLines(m.sessionDirectory() + "/raw.log");
}

QStringList samplesRows(const AcquisitionWorker& m)
{
    return readLines(m.sessionDirectory() + "/samples.csv");
}

QString rawStatus(const QStringList& rawRows, int row)
{
    return rawRows.value(row).split('\t').value(3);
}

QList<int> states(const QSignalSpy& spy)
{
    QList<int> out;
    for (const QList<QVariant>& args : spy)
        out << args.value(0).toInt();
    return out;
}

// samples-v1 con `rows` filas separadas `periodMs` en el reloj de recepción.
QString writeTimedFile(const Workspace& ws, int rows, int periodMs)
{
    SessionWriter w;
    if (!w.openRecording(QDateTime::fromString("2026-11-21T15:30:12.345Z", Qt::ISODateWithMs)))
        return QString();
    for (int i = 0; i < rows; ++i) {
        SensorData d = sample(i);
        d.rxMonoNs = int64_t(i) * periodMs * 1000000;
        d.rxUtcMs = 1795000000000 + int64_t(i) * periodMs;
        d.Roll = float(i);
        w.writeSample(d);
    }
    w.close();
    Q_UNUSED(ws);
    return w.samplesPath();
}

QString defaultPort()
{
#ifdef Q_OS_WIN
    return QStringLiteral("COM3");
#else
    return QStringLiteral("/dev/pts/3");
#endif
}

} // namespace

class TestAcquisitionWorker : public QObject
{
    Q_OBJECT

private slots:
    void init() { resetProbes(); }

    // COM-05: el constructor ya no abre el puerto; start() lo abre y, si falla,
    // reintenta con espera creciente (1 s, 2 s, 4 s... hasta 8 s).
    void startOpensDefaultPortAndRetriesWithBackoff()
    {
        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        QSignalSpy link(&worker, &AcquisitionWorker::linkStateChanged);
        QTest::qWait(300);
        QVERIFY(serialStartCalls().isEmpty());

        worker.start();
        QCOMPARE(serialStartCalls().size(), 1);
        QCOMPARE(serialStartCalls().first().first, defaultPort());
        QCOMPARE(serialStartCalls().first().second, 115200);
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Reconnecting));
        QCOMPARE(states(link), (QList<int>{AcquisitionWorker::Opening, AcquisitionWorker::Reconnecting}));
        QVERIFY(link.last().value(1).toString().contains("puerto de prueba no disponible"));
        QCOMPARE(worker.reconnectDelayMs(), 2000);   // el primer reintento espera 1 s

        QTRY_COMPARE_WITH_TIMEOUT(serialStartCalls().size(), 2, 3000);
        QCOMPARE(worker.reconnectDelayMs(), 4000);
        worker.shutdown();
    }

    void startWithDeviceConnectedOpensThePort()
    {
        serialOpenSucceeds() = true;
        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        QSignalSpy link(&worker, &AcquisitionWorker::linkStateChanged);
        worker.start();
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Open));
        QCOMPARE(states(link), (QList<int>{AcquisitionWorker::Opening, AcquisitionWorker::Open}));
        worker.shutdown();
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Closed));
    }

    // COM-05: desconexión del USB con el puerto abierto -> se cierra, se informa
    // y se reabre solo cuando el dispositivo vuelve.
    void lostDeviceIsReopenedAutomatically()
    {
        serialOpenSucceeds() = true;
        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        worker.start();
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Open));
        QSignalSpy link(&worker, &AcquisitionWorker::linkStateChanged);

        serialOpenSucceeds() = false;   // el dispositivo ya no está
        emit lastSerialReader()->linkError("dispositivo desconectado", true);
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Reconnecting));
        QVERIFY(link.last().value(1).toString().contains("dispositivo desconectado"));

        QTRY_COMPARE_WITH_TIMEOUT(serialStartCalls().size(), 2, 3000);   // reintento a 1 s, falla
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Reconnecting));

        serialOpenSucceeds() = true;    // vuelve a conectarse
        QTRY_COMPARE_WITH_TIMEOUT(int(worker.linkState()), int(AcquisitionWorker::Open), 4000);
        QCOMPARE(serialStartCalls().size(), 3);
        QCOMPARE(serialStartCalls().last().first, defaultPort());
        worker.shutdown();
    }

    // Un error no fatal (p. ej. un tiempo de espera) no cierra el enlace, y un
    // error que llega cuando no hay enlace abierto no programa otro reintento.
    void nonFatalOrLateErrorsDoNotReschedule()
    {
        serialOpenSucceeds() = true;
        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        worker.start();
        emit lastSerialReader()->linkError("tiempo de espera", false);
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Open));

        worker.shutdown();
        emit lastSerialReader()->linkError("dispositivo desconectado", true);
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Closed));
        QTest::qWait(1500);
        QCOMPARE(serialStartCalls().size(), 1);
    }

    // shutdown() detiene los reintentos.
    void shutdownStopsReconnecting()
    {
        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        worker.start();
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Reconnecting));
        worker.shutdown();
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Closed));
        QTest::qWait(1500);
        QCOMPARE(serialStartCalls().size(), 1);
    }

    // Cambio de puerto en caliente (diálogo de configuración serie).
    void setSerialReopensAndReportsTheResult()
    {
        serialOpenSucceeds() = true;
        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        QSignalSpy reconfigured(&worker, &AcquisitionWorker::serialReconfigured);
        QVERIFY(worker.setSerial("COM7", 57600));
        QCOMPARE(serialStartCalls().last(), (QPair<QString, int>("COM7", 57600)));
        QCOMPARE(worker.currentPort(), QString("COM7"));
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Open));
        QCOMPARE(reconfigured.last(), (QList<QVariant>{"COM7", 57600, true}));

        // Puerto elegido pero ausente: se informa y se sigue intentando con él.
        serialOpenSucceeds() = false;
        QVERIFY(!worker.setSerial("COM9", 9600));
        QCOMPARE(reconfigured.last(), (QList<QVariant>{"COM9", 9600, false}));
        QCOMPARE(worker.currentPort(), QString("COM9"));
        QCOMPARE(int(worker.linkState()), int(AcquisitionWorker::Reconnecting));
        QTRY_COMPARE_WITH_TIMEOUT(serialStartCalls().size(), 3, 3000);
        QCOMPARE(serialStartCalls().last(), (QPair<QString, int>("COM9", 9600)));
        worker.shutdown();
    }

    // COM-13: el troceador descarta las líneas de más de 1 KB; la adquisición
    // deja sus primeros bytes en raw.log y las cuenta como descartadas.
    void overlongLineIsLoggedAndCounted()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        emit lastSerialReader()->lineTooLong(QByteArray(1024, 'x'));
        emit lastSerialReader()->dataReceived(frame17() + "\n");
        worker.shutdown();

        QCOMPARE(worker.discardedLines(), quint64(1));
        QCOMPARE(worker.acceptedLines(), quint64(1));
        QCOMPARE(published.lines.size(), 1);
        const QStringList raw = rawLogRows(worker);
        QCOMPARE(raw.size(), 3);
        QCOMPARE(rawStatus(raw, 1), QString("overlong"));
        QCOMPARE(raw[1].split('\t').value(4), QString(1024, 'x'));
        QCOMPARE(rawStatus(raw, 2), QString("ok"));
        QCOMPARE(raw[2].split('\t').value(0), QString("2"));   // secuencia común a ambas
    }

    // Trama completa: raw.log + samples.csv con precisión completa + publicación.
    void fullFrameIsLoggedPersistedAndPublished()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        QSignalSpy processed(&worker, &AcquisitionWorker::sampleProcessed);
        worker.processRawData(frame17() + "\r\n");
        worker.shutdown();

        QCOMPARE(worker.getVectorData().size(), size_t(1));
        const SensorData s = worker.getVectorData().back();   // copia: getVectorData() devuelve una copia (DAT-19)
        QCOMPARE(s.latitude, 4.62834567);
        QCOMPARE(s.seq, uint64_t(1));
        QCOMPARE(s.invalidMask, 0u);
        QCOMPARE(processed.count(), 1);

        QCOMPARE(ws.sessions().size(), 1);
        const QStringList raw = rawLogRows(worker);
        QCOMPARE(raw.size(), 2);
        QCOMPARE(rawStatus(raw, 1), QString("ok"));
        QCOMPARE(raw[1].split('\t').value(4), QString::fromLatin1(frame17() + "\\r"));

        const QStringList rows = samplesRows(worker);
        QCOMPARE(rows.size(), 2);
        QCOMPARE(column(rows, 1, "lat"), QString("4.62834567"));
        QCOMPARE(column(rows, 1, "gps_time"), QString("04:05:06.000"));
        QCOMPARE(column(rows, 1, "alt_rel_m"), QString("123.45"));

        QCOMPARE(published.lines, QStringList{QString::fromLatin1(frame17())});
    }

    // DAT-04 invertida: sin presión la muestra queda "sin dato"; nada se fabrica.
    void frameWith15FieldsHasNoInventedPressure()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        worker.processRawData(firstFields(frame17(), 15) + "\n");
        worker.shutdown();

        QVERIFY(std::isnan(worker.getVectorData().back().pressure));
        QVERIFY(published.lines.value(0).endsWith(",123.45,,"));
        QCOMPARE(column(samplesRows(worker), 1, "press_hpa"), QString());
    }

    // DAT-08/DAT-07: la trama corta se descarta, pero queda en raw.log con su estado.
    void shortFrameIsLoggedButNotUsed()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        worker.processRawData(firstFields(frame17(), 14) + "\n");
        worker.shutdown();

        QCOMPARE(worker.getVectorData().size(), size_t(0));
        QVERIFY(published.lines.isEmpty());
        QCOMPARE(worker.discardedLines(), quint64(1));
        const QStringList raw = rawLogRows(worker);
        QCOMPARE(raw.size(), 2);
        QCOMPARE(rawStatus(raw, 1), QString("incomplete"));
        QCOMPARE(samplesRows(worker).size(), 1);   // solo el encabezado
    }

    // E7 invertida — DAT-08: un campo corrupto ya no se convierte en latitud 0.
    void corruptFieldIsRejectedNotZeroed()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        QByteArray frame = frame17();
        frame.replace("4.62834567", "4.6X834567");
        worker.processRawData(frame + "\n");
        worker.shutdown();

        QCOMPARE(worker.getVectorData().size(), size_t(0));
        QVERIFY(published.lines.isEmpty());
        QCOMPARE(rawStatus(rawLogRows(worker), 1), QString("parse_error"));
    }

    // DAT-04: un valor imposible se guarda tal cual y marcado, y no se publica.
    void impossibleLatitudeIsStoredFlaggedAndWithheld()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        QByteArray frame = frame17();
        frame.replace("4.62834567", "95.5");
        worker.processRawData(frame + "\n");
        worker.shutdown();

        const SensorData s = worker.getVectorData().back();   // copia: getVectorData() devuelve una copia (DAT-19)
        QCOMPARE(s.latitude, 95.5);
        QVERIFY(s.isInvalid(SensorField::Latitude));
        QVERIFY(published.lines.value(0).startsWith(",-74.06412345,"));
        const QStringList rows = samplesRows(worker);
        QCOMPARE(column(rows, 1, "lat"), QString("95.5"));
        QCOMPARE(column(rows, 1, "invalid"), QString("lat"));
        QCOMPARE(readLines(ws.dataDir() + "/errores_sensores.csv").size(), 2);
    }

    // Con la recepción desactivada no se procesa nada, pero los bytes se conservan.
    void disabledReceptionStillKeepsRawBytes()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        worker.setReceivingEnabled(false);
        worker.processRawData(frame17() + "\n");
        worker.shutdown();

        QCOMPARE(worker.getVectorData().size(), size_t(0));
        QVERIFY(published.lines.isEmpty());
        QCOMPARE(rawStatus(rawLogRows(worker), 1), QString("ignored"));
    }

    // DAT-10 invertida: "Reiniciar" no publica datos, avisa con sessionCleared y
    // la siguiente trama abre una sesión nueva con la secuencia desde 1.
    void clearDataPublishesNothingAndStartsANewSession()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        QSignalSpy cleared(&worker, &AcquisitionWorker::sessionCleared);
        worker.processRawData(frame17() + "\n");
        const QString firstSession = worker.sessionDirectory();
        worker.clearData();
        QCOMPARE(cleared.count(), 1);
        QCOMPARE(published.lines.size(), 1);
        QCOMPARE(worker.getVectorData().size(), size_t(0));
        QCOMPARE(readLines(firstSession + "/samples.csv").size(), 2);   // cerrada y completa

        worker.processRawData(frame17() + "\n");
        worker.shutdown();
        QVERIFY(worker.sessionDirectory() != firstSession);
        QCOMPARE(ws.sessions().size(), 2);
        QCOMPARE(worker.getVectorData().back().seq, uint64_t(1));
    }

    // DAT-18 (Etapa 3): la sesión real lleva manifiesto (origen, operador, reglas
    // aplicadas) y eventos: recepción, grabación y cierre con su motivo.
    void sessionHasManifestAndEvents()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        worker.setSerialDefaults("COM7", 57600);
        worker.setSessionOperator("  Operador de prueba ");
        AppConfig config;
        config.applyObject("perfil", QJsonObject{{"quality", QJsonObject{{"fix", QJsonObject{{"minSats", 6}}}}}}, nullptr);
        const QualityRules rules = QualityRules::fromConfig(config);
        QVERIFY(rules.sha256() != QualityRules().sha256());
        worker.setQualityRules(rules);

        QSignalSpy announced(&bus, &TelemetryBus::sessionOpened);
        worker.processRawData(frame17() + "\n");
        QCOMPARE(announced.count(), 1);   // el contrato v1 usa este mismo identificador
        QCOMPARE(announced.first().first().toString(), worker.sessionId());
        const QString dir = worker.sessionDirectory();
        const QJsonObject open = readJsonObject(dir + "/manifest.json");
        QCOMPARE(open.value("state").toString(), QString("open"));
        QCOMPARE(open.value("session_id").toString(), worker.sessionId());
        QCOMPARE(open.value("source").toObject(), (QJsonObject{{"kind", "serial"}, {"port", "COM7"}, {"baud", 57600}}));
        QCOMPARE(open.value("operator").toString(), QString("Operador de prueba"));
        QCOMPARE(open.value("quality").toObject().value("sha256").toString(), rules.sha256());

        worker.setReceivingEnabled(false);
        worker.processRawData(frame17() + "\n");   // ignorada: solo raw.log
        worker.setReceivingEnabled(true);
        worker.logEvent("recording_started", {{"file", "rec_x.csv"}});
        worker.clearData();
        worker.logEvent("recording_stopped", {});   // sin sesión abierta: no se anota

        const QJsonObject closed = readJsonObject(dir + "/manifest.json");
        QCOMPARE(closed.value("state").toString(), QString("closed"));
        QCOMPARE(closed.value("counts").toObject().value("raw_status").toObject(),
                 (QJsonObject{{"ok", 1}, {"ignored", 1}}));
        QCOMPARE(closed.value("counts").toObject().value("samples").toInt(), 1);
        const QList<QJsonObject> events = readJsonLines(dir + "/events.jsonl");
        QStringList types;
        qint64 lastMono = -1;
        for (const QJsonObject& e : events) {
            types << e.value("type").toString();
            QVERIFY(e.value("t_mono_ns").toInteger() >= lastMono);
            lastMono = e.value("t_mono_ns").toInteger();
        }
        QCOMPARE(types, (QStringList{"session_opened", "receiving", "receiving", "recording_started", "session_closed"}));
        QCOMPARE(events[0].value("port").toString(), QString("COM7"));
        QCOMPARE(events[1].value("enabled").toBool(), false);
        QCOMPARE(events[4].value("reason").toString(), QString("reset"));
        QCOMPARE(closed.value("counts").toObject().value("events").toInt(), 5);
    }

    void shutdownClosesTheSessionAndSaysWhy()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        worker.processRawData(frame17() + "\n");
        const QString dir = worker.sessionDirectory();
        worker.shutdown();
        QCOMPARE(readJsonObject(dir + "/manifest.json").value("state").toString(), QString("closed"));
        QCOMPARE(readJsonLines(dir + "/events.jsonl").last().value("reason").toString(), QString("shutdown"));
    }

    void replayResumesScanningAfterACorruptPrefix()
    {
        QTemporaryFile file;
        QVERIFY(file.open());
        file.write(QByteArray(TelemetryCsv::kSamplesHeader) + '\n');
        for (int i = 0; i < 300; ++i)
            file.write("fila dañada\n");
        file.write(QByteArray::fromStdString(TelemetryCsv::formatSample(sample())) + '\n');
        const QString path = file.fileName();
        file.close();
        ReplaySource replay;
        QVERIFY(replay.open(path));
        QVERIFY(replay.skippedLines() < 300);
        QSignalSpy finished(&replay, &ReplaySource::finished);
        replay.start();
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.first().first().toLongLong(), qint64(1));
        QCOMPARE(replay.skippedLines(), 300);
        QVERIFY(replay.error().isEmpty());
    }

    void replayReportsFailureWhenDeferredScanFindsNoValidRows()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QTemporaryFile file;
        QVERIFY(file.open());
        file.write(QByteArray(TelemetryCsv::kSamplesHeader) + '\n');
        for (int i = 0; i < 300; ++i)
            file.write("fila dañada\n");
        const QString path = file.fileName();
        file.close();

        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        QSignalSpy failed(&worker, &AcquisitionWorker::replayFailed);
        QSignalSpy finished(&worker, &AcquisitionWorker::replayFinished);
        QVERIFY(worker.loadFromCsv(path));
        QTRY_COMPARE(failed.count(), 1);
        QVERIFY(worker.lastError().contains("filas de datos legibles"));
        QCOMPARE(finished.count(), 0);
        worker.endReplay();
        QVERIFY(worker.isReceivingEnabled());
    }

    // E5 invertida — DAT-02/UI-04: reproducir una sesión v1 conserva la precisión
    // y la fecha GPS; al terminar la reproducción la recepción vuelve a su estado.
    void replayOfSessionKeepsPrecisionAndRestoresReception()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QString samples;
        {
            TelemetryBus recorderBus;
            AcquisitionWorker recorder(&recorderBus);
            for (int i = 0; i < 3; ++i)
                recorder.processRawData(frame17() + "\n");
            samples = recorder.sessionDirectory() + "/samples.csv";
        }
        resetProbes();

        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        QSignalSpy rx(&worker, &AcquisitionWorker::receivingEnabledChanged);
        QSignalSpy finished(&worker, &AcquisitionWorker::replayFinished);
        QVERIFY(worker.loadFromCsv(samples));
        // REN-06: la reproducción es asíncrona (reloj propio); llega enseguida a «Máx».
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.first().first().toLongLong(), qint64(3));
        QCOMPARE(worker.getVectorData().size(), size_t(3));
        QVERIFY(worker.getVectorData()[0].replayed);
        QCOMPARE(worker.getVectorData()[0].latitude, 4.62834567);
        QCOMPARE(QString::fromStdString(worker.getVectorData()[0].date), QString("2001-02-03"));
        QCOMPARE(published.lines.size(), 3);
        QCOMPARE(worker.isReceivingEnabled(), false);
        QCOMPARE(rx.count(), 1);
        QCOMPARE(rx.last().first().toBool(), false);

        worker.endReplay();
        QCOMPARE(worker.isReceivingEnabled(), true);
        QCOMPARE(rx.last().first().toBool(), true);
    }

    // Si la recepción estaba desactivada antes de reproducir, sigue así después.
    void replayRestoresAPreviouslyDisabledReception()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        worker.setReceivingEnabled(false);
        QVERIFY(worker.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        worker.endReplay();
        QCOMPARE(worker.isReceivingEnabled(), false);
    }

    // DAT-11: los CSV raw del simulador (17 columnas) ya se pueden reproducir.
    void replayOfLegacyRawFileWorks()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        QVERIFY(worker.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        QTRY_COMPARE(published.lines.size(), 1888);
        QCOMPARE(worker.getVectorData().size(), size_t(1888));
        // Sin tiempos en el archivo: 5 Hz sintetizados para el eje y el reloj.
        QCOMPARE(published.samples[10].rxMonoNs, 10 * ReplaySource::kNominalPeriodNs);
        QCOMPARE(published.samples[10].rxUtcMs, int64_t(0));
        // Sin secuencia en el archivo: número de fila (el contrato v1 necesita que avance).
        QCOMPARE(published.samples[10].seq, uint64_t(11));
        QCOMPARE(published.samples.back().seq, uint64_t(1888));
        QVERIFY(published.samples[10].replayed);
    }

    // REN-06: el reloj de reproducción sigue los tiempos de recepción del archivo
    // y la velocidad elegida.
    void replayFollowsItsClockAndSpeed_data()
    {
        QTest::addColumn<double>("speed");
        QTest::addColumn<int>("minMs");
        QTest::addColumn<int>("maxMs");
        QTest::newRow("1x: 1 s de datos") << 1.0 << 900 << 2500;
        QTest::newRow("10x: 1 s de datos") << 10.0 << 70 << 600;
    }
    void replayFollowsItsClockAndSpeed()
    {
        QFETCH(double, speed);
        QFETCH(int, minMs);
        QFETCH(int, maxMs);
        Workspace ws;
        QVERIFY(ws.isValid());
        const QString file = writeTimedFile(ws, 11, 100);   // 0 a 1 s
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        worker.setReplaySpeed(speed);
        QSignalSpy finished(&worker, &AcquisitionWorker::replayFinished);
        QElapsedTimer t;
        t.start();
        QVERIFY(worker.loadFromCsv(file));
        QVERIFY(finished.wait(5000));
        const qint64 elapsed = t.elapsed();
        qInfo("%gx: 1 s de datos reproducido en %lld ms", speed, elapsed);
        QVERIFY2(elapsed >= minMs && elapsed <= maxMs, qPrintable(QString::number(elapsed)));
        QCOMPARE(published.samples.size(), size_t(11));
        QCOMPARE(published.samples.back().rxMonoNs, int64_t(1000000000));   // tiempos originales
    }

    // La pausa detiene el reloj: al seguir no se publica de golpe lo atrasado.
    void replayPauseStopsTheClock()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const QString file = writeTimedFile(ws, 21, 100);   // 2 s
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        worker.setReplaySpeed(1.0);
        QVERIFY(worker.loadFromCsv(file));
        QTRY_VERIFY(published.samples.size() >= 3);
        worker.setReplayPaused(true);
        const size_t atPause = published.samples.size();
        QTest::qWait(400);
        QCOMPARE(published.samples.size(), atPause);
        worker.setReplayPaused(false);
        QTest::qWait(150);
        QVERIFY2(published.samples.size() <= atPause + 3, qPrintable(QString::number(published.samples.size())));
        QTRY_COMPARE_WITH_TIMEOUT(published.samples.size(), size_t(21), 5000);
    }

    // Control de flujo: sin confirmación de la interfaz no sale el siguiente lote.
    void replayFlowControlWaitsForTheInterface()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        worker.setReplayFlowControl(true);
        QSignalSpy batches(&worker, &AcquisitionWorker::replayBatchPublished);
        QVERIFY(worker.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        QVERIFY(batches.wait(2000));
        QTest::qWait(100);
        QCOMPARE(batches.count(), 1);
        QCOMPARE(published.samples.size(), size_t(ReplaySource::kBatchRows));
        worker.acknowledgeReplay(batches.first().first().toULongLong());
        QTRY_COMPARE(batches.count(), 2);
        QCOMPARE(published.samples.size(), size_t(2 * ReplaySource::kBatchRows));
        worker.endReplay();
    }

    // Con una sesión abierta, la reproducción queda en sus eventos.
    void replayIsLoggedInTheSession()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        worker.processRawData(frame17() + "\n");
        const QString dir = worker.sessionDirectory();
        QSignalSpy finished(&worker, &AcquisitionWorker::replayFinished);
        QVERIFY(worker.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        QVERIFY(finished.wait(5000));
        worker.endReplay();
        worker.shutdown();
        QStringList types;
        for (const QJsonObject& e : readJsonLines(dir + "/events.jsonl"))
            types << e.value("type").toString();
        QVERIFY2(types.contains("replay_started") && types.contains("replay_finished"), qPrintable(types.join(',')));
    }

    // DAT-19: el historial está acotado; se descartan las muestras más antiguas.
    void historyIsBounded()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        AcquisitionWorker worker(&bus);
        const QByteArray frame = frame17() + "\n";
        const int total = int(AcquisitionWorker::kHistoryLimit) + 500;
        for (int i = 0; i < total; ++i)
            worker.processRawData(frame);
        const std::vector<SensorData> history = worker.getVectorData();
        QCOMPARE(history.size(), AcquisitionWorker::kHistoryLimit);
        QCOMPARE(history.front().seq, uint64_t(501));
        QCOMPARE(history.back().seq, uint64_t(total));
        worker.shutdown();
    }

    // UI-04 invertida: un archivo ilegible no cambia el estado de recepción.
    void failedReplayKeepsReceptionEnabled()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        QSignalSpy rx(&worker, &AcquisitionWorker::receivingEnabledChanged);
        QVERIFY(!worker.loadFromCsv("no-existe-buho.csv"));
        QCOMPARE(worker.isReceivingEnabled(), true);
        QCOMPARE(rx.count(), 0);
        QVERIFY(!worker.lastError().isEmpty());
    }

    void receivingEnabledChangedIsEmittedOnlyOnChange()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        QSignalSpy rx(&worker, &AcquisitionWorker::receivingEnabledChanged);
        worker.setReceivingEnabled(true);
        worker.setReceivingEnabled(false);
        worker.setReceivingEnabled(false);
        QCOMPARE(rx.count(), 1);
    }

    // REN-01: coste por muestra de la adquisición (en la Etapa 0 se midieron
    // 7,4–8,4 ms en el hilo de la interfaz; desde la Etapa 2 corre en su hilo).
    void perSampleCostIsWithinBudget()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        AcquisitionWorker worker(&bus);
        const QByteArray frame = frame17() + "\r\n";
        worker.processRawData(frame);   // abre la sesión fuera de la medición
        const int n = 3000;
        QElapsedTimer t;
        t.start();
        for (int i = 0; i < n; ++i)
            worker.processRawData(frame);
        const double usPerSample = double(t.nsecsElapsed()) / 1000.0 / n;
        worker.shutdown();
        qInfo("coste medio por muestra: %.1f us", usPerSample);
        QVERIFY2(usPerSample < 200.0, qPrintable(QString("%1 us/muestra").arg(usPerSample)));
        QCOMPARE(samplesRows(worker).size(), n + 2);
    }
};

QTEST_GUILESS_MAIN(TestAcquisitionWorker)
#include "tst_acquisition_worker.moc"
