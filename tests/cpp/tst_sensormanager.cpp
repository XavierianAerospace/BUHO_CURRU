// SensorManager (Source_Files/SensorManager.cpp) — Etapa 1.
//
// Se compila el SensorManager REAL con dobles de DataTopic y SerialReader
// (tests/cpp/fakes): no se abre COM3 ni el puerto TCP 5000.
//
// Defectos fijados en la Etapa 0 que ahora deben estar corregidos:
//   DAT-08  campo corrupto -> 0; trama corta descartada sin rastro
//   DAT-04  trama de 15 campos -> presión fabricada 1013,25
//   DAT-07  sin bitácora cruda
//   DAT-10  "Reiniciar" publicaba un registro en ceros
//   DAT-02  la reproducción recuperaba lat/lon con 3 decimales y la hora del PC
//   UI-04   cargar una sesión (aunque fallara) dejaba la recepción desactivada
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "SensorManager.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QtTest>

#include <cmath>

using namespace buho_test;

namespace {

QStringList rawLogRows(const SensorManager& m)
{
    return readLines(m.sessionDirectory() + "/raw.log");
}

QStringList samplesRows(const SensorManager& m)
{
    return readLines(m.sessionDirectory() + "/samples.csv");
}

QString rawStatus(const QStringList& rawRows, int row)
{
    return rawRows.value(row).split('\t').value(3);
}

} // namespace

class TestSensorManager : public QObject
{
    Q_OBJECT

private slots:
    void init() { resetProbes(); }

    // Sin cambios en la Etapa 1 (configuración de puerto: Etapa 2).
    void constructorOpensHardcodedPortAfterDelay()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        QVERIFY(serialStartCalls().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(serialStartCalls().size(), 1, 3000);
#ifdef Q_OS_WIN
        QCOMPARE(serialStartCalls().first().first, QString("COM3"));
#else
        QCOMPARE(serialStartCalls().first().first, QString("/dev/pts/3"));
#endif
        QCOMPARE(serialStartCalls().first().second, 115200);
    }

    // Trama completa: raw.log + samples.csv con precisión completa + publicación.
    void fullFrameIsLoggedPersistedAndPublished()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        QSignalSpy processed(&manager, &SensorManager::sampleProcessed);
        manager.processRawData(frame17() + "\r\n");
        manager.shutdown();

        QCOMPARE(manager.getVectorData().size(), size_t(1));
        const SensorData& s = manager.getVectorData().back();
        QCOMPARE(s.latitude, 4.62834567);
        QCOMPARE(s.seq, uint64_t(1));
        QCOMPARE(s.invalidMask, 0u);
        QCOMPARE(processed.count(), 1);

        QCOMPARE(ws.sessions().size(), 1);
        const QStringList raw = rawLogRows(manager);
        QCOMPARE(raw.size(), 2);
        QCOMPARE(rawStatus(raw, 1), QString("ok"));
        QCOMPARE(raw[1].split('\t').value(4), QString::fromLatin1(frame17() + "\\r"));

        const QStringList rows = samplesRows(manager);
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
        SensorManager manager(&bus);
        manager.processRawData(firstFields(frame17(), 15) + "\n");
        manager.shutdown();

        QVERIFY(std::isnan(manager.getVectorData().back().pressure));
        QVERIFY(published.lines.value(0).endsWith(",123.45,,"));
        QCOMPARE(column(samplesRows(manager), 1, "press_hpa"), QString());
    }

    // DAT-08/DAT-07: la trama corta se descarta, pero queda en raw.log con su estado.
    void shortFrameIsLoggedButNotUsed()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        manager.processRawData(firstFields(frame17(), 14) + "\n");
        manager.shutdown();

        QCOMPARE(manager.getVectorData().size(), size_t(0));
        QVERIFY(published.lines.isEmpty());
        QCOMPARE(manager.discardedLines(), quint64(1));
        const QStringList raw = rawLogRows(manager);
        QCOMPARE(raw.size(), 2);
        QCOMPARE(rawStatus(raw, 1), QString("incomplete"));
        QCOMPARE(samplesRows(manager).size(), 1);   // solo el encabezado
    }

    // E7 invertida — DAT-08: un campo corrupto ya no se convierte en latitud 0.
    void corruptFieldIsRejectedNotZeroed()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        QByteArray frame = frame17();
        frame.replace("4.62834567", "4.6X834567");
        manager.processRawData(frame + "\n");
        manager.shutdown();

        QCOMPARE(manager.getVectorData().size(), size_t(0));
        QVERIFY(published.lines.isEmpty());
        QCOMPARE(rawStatus(rawLogRows(manager), 1), QString("parse_error"));
    }

    // DAT-04: un valor imposible se guarda tal cual y marcado, y no se publica.
    void impossibleLatitudeIsStoredFlaggedAndWithheld()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        QByteArray frame = frame17();
        frame.replace("4.62834567", "95.5");
        manager.processRawData(frame + "\n");
        manager.shutdown();

        const SensorData& s = manager.getVectorData().back();
        QCOMPARE(s.latitude, 95.5);
        QVERIFY(s.isInvalid(SensorField::Latitude));
        QVERIFY(published.lines.value(0).startsWith(",-74.06412345,"));
        const QStringList rows = samplesRows(manager);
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
        SensorManager manager(&bus);
        manager.setReceivingEnabled(false);
        manager.processRawData(frame17() + "\n");
        manager.shutdown();

        QCOMPARE(manager.getVectorData().size(), size_t(0));
        QVERIFY(published.lines.isEmpty());
        QCOMPARE(rawStatus(rawLogRows(manager), 1), QString("ignored"));
    }

    // DAT-10 invertida: "Reiniciar" no publica datos y la siguiente trama abre
    // una sesión nueva con la secuencia desde 1.
    void clearDataPublishesNothingAndStartsANewSession()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        manager.processRawData(frame17() + "\n");
        const QString firstSession = manager.sessionDirectory();
        manager.clearData();
        QCOMPARE(published.lines.size(), 1);
        QCOMPARE(manager.getVectorData().size(), size_t(0));
        QCOMPARE(readLines(firstSession + "/samples.csv").size(), 2);   // cerrada y completa

        manager.processRawData(frame17() + "\n");
        manager.shutdown();
        QVERIFY(manager.sessionDirectory() != firstSession);
        QCOMPARE(ws.sessions().size(), 2);
        QCOMPARE(manager.getVectorData().back().seq, uint64_t(1));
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
            SensorManager recorder(&recorderBus);
            for (int i = 0; i < 3; ++i)
                recorder.processRawData(frame17() + "\n");
            samples = recorder.sessionDirectory() + "/samples.csv";
        }
        resetProbes();

        TelemetryBus bus;

        BusRecorder published(&bus);

        SensorManager manager(&bus);
        QSignalSpy rx(&manager, &SensorManager::receivingEnabledChanged);
        QVERIFY(manager.loadFromCsv(samples));
        QCOMPARE(manager.getVectorData().size(), size_t(3));
        QCOMPARE(manager.getVectorData()[0].latitude, 4.62834567);
        QCOMPARE(QString::fromStdString(manager.getVectorData()[0].date), QString("2001-02-03"));
        QCOMPARE(published.lines.size(), 3);
        QCOMPARE(manager.isReceivingEnabled(), false);
        QCOMPARE(rx.count(), 1);
        QCOMPARE(rx.last().first().toBool(), false);

        manager.endReplay();
        QCOMPARE(manager.isReceivingEnabled(), true);
        QCOMPARE(rx.last().first().toBool(), true);
    }

    // Si la recepción estaba desactivada antes de reproducir, sigue así después.
    void replayRestoresAPreviouslyDisabledReception()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        manager.setReceivingEnabled(false);
        QVERIFY(manager.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        manager.endReplay();
        QCOMPARE(manager.isReceivingEnabled(), false);
    }

    // DAT-11: los CSV raw del simulador (17 columnas) ya se pueden reproducir.
    void replayOfLegacyRawFileWorks()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        QVERIFY(manager.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        QCOMPARE(manager.getVectorData().size(), size_t(1888));
        QCOMPARE(published.lines.size(), 1888);
    }

    // UI-04 invertida: un archivo ilegible no cambia el estado de recepción.
    void failedReplayKeepsReceptionEnabled()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        QSignalSpy rx(&manager, &SensorManager::receivingEnabledChanged);
        QVERIFY(!manager.loadFromCsv("no-existe-buho.csv"));
        QCOMPARE(manager.isReceivingEnabled(), true);
        QCOMPARE(rx.count(), 0);
        QVERIFY(!manager.lastError().isEmpty());
    }

    void receivingEnabledChangedIsEmittedOnlyOnChange()
    {
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        QSignalSpy rx(&manager, &SensorManager::receivingEnabledChanged);
        manager.setReceivingEnabled(true);
        manager.setReceivingEnabled(false);
        manager.setReceivingEnabled(false);
        QCOMPARE(rx.count(), 1);
    }

    // REN-01: coste por muestra en el hilo de la interfaz (antes 7,4–8,4 ms medidos).
    void perSampleCostIsWithinBudget()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        TelemetryBus bus;
        BusRecorder published(&bus);
        SensorManager manager(&bus);
        const QByteArray frame = frame17() + "\r\n";
        manager.processRawData(frame);   // abre la sesión fuera de la medición
        const int n = 3000;
        QElapsedTimer t;
        t.start();
        for (int i = 0; i < n; ++i)
            manager.processRawData(frame);
        const double usPerSample = double(t.nsecsElapsed()) / 1000.0 / n;
        manager.shutdown();
        qInfo("coste medio por muestra: %.1f us", usPerSample);
        QVERIFY2(usPerSample < 200.0, qPrintable(QString("%1 us/muestra").arg(usPerSample)));
        QCOMPARE(samplesRows(manager).size(), n + 2);
    }
};

QTEST_GUILESS_MAIN(TestSensorManager)
#include "tst_sensormanager.moc"
