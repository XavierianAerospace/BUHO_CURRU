// Caracterización de SensorManager (Source_Files/SensorManager.cpp): parser de la
// trama serie, persistencia, limpieza, publicación y reproducción ("Ver antiguos").
//
// Se compila el SensorManager REAL con dobles de DataTopic y SerialReader
// (tests/cpp/fakes): no se abre COM3 ni el puerto TCP 5000.
//
//   DAT-08  campo corrupto -> 0 sin error; trama con < 15 campos descartada sin rastro
//   DAT-04  trama de 15 campos -> presión fabricada 1013.25
//   DAT-02  la reproducción de una sesión recupera lat/lon con 3 decimales
//   UI-04   cargar una sesión (aunque falle) deja la recepción en vivo desactivada
//   "Reiniciar" publica un registro en ceros
#include "BuhoTestSupport.h"
#include "FakeProbes.h"
#include "SensorManager.h"

#include <QtTest>

using namespace buho_test;

namespace {

const QByteArray kFrame17 =
    "4.62834567,-74.06412345,2001-02-03,04:05:06.000,1.00,9,0.90,1.50,-2.25,10.00,"
    "45.00,45.00,45.00,45.00,123.45,752.00,18.00";

QByteArray firstFields(const QByteArray& line, int n)
{
    return line.split(',').mid(0, n).join(',');
}

} // namespace

class TestSensorManager : public QObject
{
    Q_OBJECT

private slots:
    void init() { resetProbes(); }

    // Al construirse intenta abrir un puerto fijo a 115200 baudios tras 200 ms.
    void constructorOpensHardcodedPortAfterDelay()
    {
        SensorManager manager;
        QVERIFY(serialStartCalls().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(serialStartCalls().size(), 1, 3000);
#ifdef Q_OS_WIN
        QCOMPARE(serialStartCalls().first().first, QString("COM3"));
#else
        QCOMPARE(serialStartCalls().first().first, QString("/dev/pts/3"));
#endif
        QCOMPARE(serialStartCalls().first().second, 115200);
    }

    // Trama completa: se guarda RAW, se limpia, se guarda procesada y se publica.
    void fullFrameIsPersistedCleanedAndPublished()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SensorManager manager;
        manager.processRawData(kFrame17 + "\r\n");

        QCOMPARE(manager.getVectorData().size(), size_t(1));
        const SensorData& s = manager.getVectorData().back();
        QCOMPARE(s.latitude, 4.62834567);
        QCOMPARE(s.longitude, -74.06412345);
        QCOMPARE(QString::fromStdString(s.date), QString("2001-02-03"));
        QCOMPARE(s.satellites, 9);
        QCOMPARE(s.Pitch, -2.25f);
        QCOMPARE(s.AltDiff, 123.45f);
        QCOMPARE(s.pressure, 752.0f);

        const QStringList raw = readLines(ws.path("Source_Py/raw_telemetry.csv"));
        QCOMPARE(raw.size(), 2);
        QCOMPARE(raw[1], QString("4.62835,-74.0641,2001-02-03,04:05:06.000,1,9,0.9,1.5,-2.25,10,45,45,45,45,123.45,752,18"));
        const QStringList processed = readLines(ws.path("Source_Py/processed_telemetry.csv"));
        QCOMPARE(processed, QStringList{raw[1]});

        QCOMPARE(publishedPayloads(), QStringList{QString::fromLatin1(kFrame17)});
        QCOMPARE(filesIn(ws.path("data"), "clean_session_*.csv").size(), 1);
    }

    // DAT-04: sin presión/temperatura el RAW guarda 0 y el dato limpio publica 1013.25.
    void frameWith15FieldsGetsFabricatedPressure()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SensorManager manager;
        manager.processRawData(firstFields(kFrame17, 15) + "\n");

        QCOMPARE(manager.getVectorData().size(), size_t(1));
        QCOMPARE(manager.getVectorData().back().pressure, 1013.25f);
        QCOMPARE(manager.getVectorData().back().temperature, 0.0f);
        const QStringList raw = readLines(ws.path("Source_Py/raw_telemetry.csv"));
        QVERIFY(raw.value(1).endsWith(",123.45,0,0"));
        QVERIFY(publishedPayloads().value(0).endsWith(",123.45,1013.25,0.00"));
    }

    // DAT-08: una trama con menos de 15 campos se descarta sin contador ni registro.
    void shortFrameIsDroppedWithoutTrace()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SensorManager manager;
        manager.processRawData(firstFields(kFrame17, 14) + "\n");

        QCOMPARE(manager.getVectorData().size(), size_t(0));
        QVERIFY(publishedPayloads().isEmpty());
        QVERIFY(!QFileInfo::exists(ws.path("Source_Py/raw_telemetry.csv")));
        QVERIFY(!QFileInfo::exists(ws.path("data")));
    }

    // DAT-08: un campo corrupto se convierte en 0 y se persiste y publica como dato válido.
    void corruptLatitudeBecomesZero()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SensorManager manager;
        QByteArray frame = kFrame17;
        frame.replace("4.62834567", "4.6X834567");
        manager.processRawData(frame + "\n");

        QCOMPARE(manager.getVectorData().size(), size_t(1));
        QCOMPARE(manager.getVectorData().back().latitude, 0.0);
        QVERIFY(readLines(ws.path("Source_Py/raw_telemetry.csv")).value(1).startsWith("0,-74.0641,"));
        QVERIFY(publishedPayloads().value(0).startsWith("0.00000000,-74.06412345,"));
    }

    // Los campos adicionales se ignoran sin aviso.
    void extraFieldsAreIgnored()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SensorManager manager;
        manager.processRawData(kFrame17 + ",99,98\n");
        QCOMPARE(manager.getVectorData().size(), size_t(1));
        QCOMPARE(manager.getVectorData().back().temperature, 18.0f);
    }

    void disabledReceptionIgnoresFrames()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SensorManager manager;
        manager.setReceivingEnabled(false);
        manager.processRawData(kFrame17 + "\n");
        QCOMPARE(manager.getVectorData().size(), size_t(0));
        QVERIFY(publishedPayloads().isEmpty());
        QVERIFY(!QFileInfo::exists(ws.path("Source_Py/raw_telemetry.csv")));
    }

    // "Reiniciar": vacía el historial y publica un registro en ceros.
    void clearDataPublishesZeroRecord()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        SensorManager manager;
        manager.processRawData(kFrame17 + "\n");
        manager.clearData();
        QCOMPARE(manager.getVectorData().size(), size_t(0));
        QCOMPARE(publishedPayloads().size(), 2);
        QCOMPARE(publishedPayloads().last(), SensorData{}.serialize());
    }

    // "Ver antiguos" sobre un CSV de sesión: posición con 3 decimales, fecha/hora
    // del PC en todas las filas y recepción en vivo desactivada al terminar.
    void replayOfSessionFileLosesPrecisionAndStopsLiveReception()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        {
            DataCleaner cleaner;
            cleanOne(cleaner, sample(0));
            cleanOne(cleaner, sample(5));
            cleanOne(cleaner, sample(10));
            cleaner.reset();
        }
        const QFileInfoList sessions = filesIn(ws.path("data"), "clean_session_*.csv");
        QCOMPARE(sessions.size(), 1);
        const QString pcDate = readLines(sessions.first().absoluteFilePath()).value(1).section(',', 3, 3);

        SensorManager manager;
        QVERIFY(manager.loadFromCsv(sessions.first().absoluteFilePath()));
        QCOMPARE(manager.getVectorData().size(), size_t(3));
        QCOMPARE(manager.getVectorData()[0].latitude, 4.628);
        QCOMPARE(manager.getVectorData()[0].longitude, -74.064);
        QCOMPARE(QString::fromStdString(manager.getVectorData()[0].date), pcDate);
        QVERIFY(pcDate != "2001-02-03");
        QCOMPARE(manager.getVectorData()[1].secs, 1.0f);
        QCOMPARE(publishedPayloads().size(), 3);
        QVERIFY(publishedPayloads()[0].startsWith("4.62800000,-74.06400000,"));

        QCOMPARE(manager.isReceivingEnabled(), false);
        manager.processRawData(kFrame17 + "\n");
        QCOMPARE(manager.getVectorData().size(), size_t(3));   // la trama en vivo se ignora
    }

    // Los CSV raw del simulador (17 columnas) no se pueden reproducir: se exigen 18.
    void replayOfRawTelemetryFileIsSkippedSilently()
    {
        SensorManager manager;
        QVERIFY(manager.loadFromCsv(QStringLiteral(BUHO_FIXTURES_DIR "/legacy/raw_telemetry.csv")));
        QCOMPARE(manager.getVectorData().size(), size_t(0));
        QVERIFY(publishedPayloads().isEmpty());
    }

    // UI-04: aunque el archivo no exista, la recepción en vivo queda desactivada.
    void failedReplayStillDisablesLiveReception()
    {
        SensorManager manager;
        QVERIFY(manager.isReceivingEnabled());
        QVERIFY(!manager.loadFromCsv("no-existe-buho.csv"));
        QCOMPARE(manager.isReceivingEnabled(), false);
    }
};

QTEST_GUILESS_MAIN(TestSensorManager)
#include "tst_sensormanager.moc"
