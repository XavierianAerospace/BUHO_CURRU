// Caracterización de los formatos CSV que escribe la aplicación
// (Source_Files/data/FileHelper.cpp, a través de DataCleaner y SensorManager).
//
//   E5  DAT-02  el CSV de sesión (el que reproduce "Ver antiguos") guarda 3 decimales
//               y la fecha/hora del PC en lugar de la del GPS; encabezado con "Hora" doble
//   E6  DAT-09  raw_telemetry.csv con 6 cifras significativas; processed sin encabezado
//   DAT-03      el CSV de sesión permanece vacío en disco hasta que se cierra
#include "BuhoTestSupport.h"
#include "FileHelper.h"

#include <QRegularExpression>
#include <QtTest>

using namespace buho_test;

namespace {

QString sessionFile(const Workspace& ws)
{
    const QFileInfoList files = filesIn(ws.path("data"), "clean_session_*.csv");
    return files.size() == 1 ? files.first().absoluteFilePath() : QString();
}

const char* kSessionHeader =
    "Hora,Latitud,Longitud,Fecha,Hora,Segundos,Satélites,HDOP,Roll,Pitch,Yaw,"
    "Servo1,Servo2,Servo3,Servo4,AltDiff,Presión,Temperatura";

const char* kRawHeader =
    "Latitud,Longitud,Fecha,HoraUTC,Segundos,Satélites,HDOP,Roll,Pitch,Yaw,"
    "Servo1,Servo2,Servo3,Servo4,AltDiff,Presion,Temperatura";

const char* kRecHeader =
    "Latitud,Longitud,Fecha,Hora,Segundos,Satélites,HDOP,Roll,Pitch,Yaw,"
    "Servo1,Servo2,Servo3,Servo4,AltDiff,Presión,Temperatura";

} // namespace

class TestPersistence : public QObject
{
    Q_OBJECT

private slots:
    // E5: el encabezado repite la columna "Hora" (la primera es el tiempo relativo).
    void sessionFileHeaderRepeatsHoraColumn()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        {
            DataCleaner cleaner;
            cleanOne(cleaner, sample());
            cleaner.reset();
        }
        const QString path = sessionFile(ws);
        QVERIFY2(!path.isEmpty(), "se esperaba exactamente un clean_session_*.csv");
        const QStringList lines = readLines(path);
        QCOMPARE(lines.size(), 2);
        QCOMPARE(lines[0], QString::fromUtf8(kSessionHeader));
    }

    // E5 — DAT-02: 3 decimales (≈ 111 m de resolución en lat/lon) y fecha/hora
    // del PC al abrir la sesión, no la fecha/hora GPS de cada muestra.
    void sessionFileKeepsThreeDecimalsAndPcClock()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        {
            DataCleaner cleaner;
            cleanOne(cleaner, sample(0));
            cleanOne(cleaner, sample(5));   // secs = 1.0
            cleaner.reset();
        }
        const QStringList lines = readLines(sessionFile(ws));
        QCOMPARE(lines.size(), 3);
        const QStringList c0 = lines[1].split(',');
        QCOMPARE(c0.size(), 18);
        QCOMPARE(c0[0], QString("0.000"));          // "Hora" = tiempo relativo = secs
        QCOMPARE(c0[1], QString("4.628"));          // entrada 4.62834567
        QCOMPARE(c0[2], QString("-74.064"));        // entrada -74.06412345
        QVERIFY(QRegularExpression("^\\d{4}-\\d{2}-\\d{2}$").match(c0[3]).hasMatch());
        QVERIFY(QRegularExpression("^\\d{2}:\\d{2}:\\d{2}\\.\\d{3}$").match(c0[4]).hasMatch());
        QVERIFY2(c0[3] != "2001-02-03", "la fecha GPS de la muestra no se guarda");
        QVERIFY2(c0[4] != "04:05:06.000", "la hora GPS de la muestra no se guarda");
        QCOMPARE(c0.mid(5).join(','),
                 QString("0.000,9,0.900,1.000,1.000,10.000,45.000,45.000,45.000,45.000,0.000,752.000,18.000"));
        const QStringList c1 = lines[2].split(',');
        QCOMPARE(c1[0], QString("1.000"));
        QCOMPARE(c1[5], QString("1.000"));
        QCOMPARE(c1[3], c0[3]);   // misma fecha/hora de inicio en todas las filas
        QCOMPARE(c1[4], c0[4]);
    }

    // DAT-03: mientras la sesión está abierta el archivo existe pero está vacío
    // en disco (todo queda en el búfer del ofstream hasta cerrarlo).
    void sessionFileStaysEmptyUntilClosed()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        DataCleaner cleaner;
        for (int i = 0; i < 3; ++i)
            cleanOne(cleaner, sample(i));
        const QString path = sessionFile(ws);
        QVERIFY(!path.isEmpty());
        QCOMPARE(QFileInfo(path).size(), qint64(0));
        cleaner.reset();
        QCOMPARE(readLines(path).size(), 4);   // encabezado + 3 filas, solo tras cerrar
    }

    // E6 — DAT-09: raw_telemetry.csv con encabezado propio y 6 cifras significativas.
    void rawFileHasHeaderAndSixSignificantDigits()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        FileHelper::appendRawData("../Source_Py/raw_telemetry.csv", sample());
        const QStringList lines = readLines(ws.path("Source_Py/raw_telemetry.csv"));
        QCOMPARE(lines.size(), 2);
        QCOMPARE(lines[0], QString::fromUtf8(kRawHeader));
        QCOMPARE(lines[1], QString("4.62835,-74.0641,2001-02-03,04:05:06.000,0,9,0.9,1,1,10,45,45,45,45,0,752,18"));
    }

    // E6: el CSV procesado no tiene encabezado.
    void processedFileHasNoHeader()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QVERIFY(QDir(ws.root()).mkpath("Source_Py"));
        FileHelper::appendCleanData("../Source_Py/processed_telemetry.csv", {sample(), sample(5)});
        const QStringList lines = readLines(ws.path("Source_Py/processed_telemetry.csv"));
        QCOMPARE(lines.size(), 2);
        QCOMPARE(lines[0], QString("4.62835,-74.0641,2001-02-03,04:05:06.000,0,9,0.9,1,1,10,45,45,45,45,0,752,18"));
        QCOMPARE(lines[1].section(',', 4, 4), QString("1"));
    }

    // appendCleanData no crea la carpeta: si no existe, los datos se pierden sin
    // error (en producción funciona solo porque appendRawData se llama antes).
    void processedFileIsSilentlyLostWhenFolderIsMissing()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        FileHelper::appendCleanData("../Source_Py/processed_telemetry.csv", {sample()});
        QVERIFY(!QFileInfo::exists(ws.path("Source_Py/processed_telemetry.csv")));
    }

    // Grabación REC (botón "Grabar"): al detener se antepone la duración.
    void recordingPrependsDurationLine()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        FileHelper rec;
        rec.iniciarGrabacion();
        rec.escribirDuranteGrabacion(sample(0));
        rec.escribirDuranteGrabacion(sample(5));
        rec.tiempoGrabado = QTime(0, 1, 30);
        rec.detenerGrabacion();
        const QFileInfoList files = filesIn(ws.path("data"), "rec_Date_*_Time_*.csv");
        QCOMPARE(files.size(), 1);
        const QStringList lines = readLines(files.first().absoluteFilePath());
        QCOMPARE(lines.size(), 4);
        QCOMPARE(lines[0], QString::fromUtf8("Tiempo de grabación: 00:01:30"));
        QCOMPARE(lines[1], QString::fromUtf8(kRecHeader));
        QCOMPARE(lines[2], QString("4.62835,-74.0641,2001-02-03,04:05:06.000,0,9,0.9,1,1,10,45,45,45,45,0,752,18"));
        QCOMPARE(lines[3].section(',', 4, 4), QString("1"));
    }
};

QTEST_GUILESS_MAIN(TestPersistence)
#include "tst_persistence.moc"
