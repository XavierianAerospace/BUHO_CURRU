// Registros con rotación (Etapa 7, TC-DIST-07): la aplicación escribe lo que
// antes se perdía (no tiene consola) y ningún registro crece sin límite.
#include "infrastructure/logging/AppLog.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

namespace {

QByteArray readAll(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void fill(const QString& path, qint64 bytes, char c)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArray(int(bytes), c));
}

int previousCalls = 0;
void previousHandler(QtMsgType, const QMessageLogContext&, const QString&) { ++previousCalls; }

} // namespace

class TestLogging : public QObject
{
    Q_OBJECT

private slots:
    void rotationKeepsTheNewestFiles()
    {
        QTemporaryDir dir;
        const QString log = dir.filePath("visor.log");
        QVERIFY(LogFiles::rotateIfLarger(log, 10, 3));   // no existe: nada que hacer
        fill(log, 5, 'a');
        QVERIFY(LogFiles::rotateIfLarger(log, 10, 3));
        QVERIFY(QFile::exists(log) && !QFile::exists(log + ".1"));   // bajo el límite: se queda
        for (char c : {'b', 'c', 'd', 'e'}) {
            fill(log, 11, c);
            QVERIFY(LogFiles::rotateIfLarger(log, 10, 3));
            QVERIFY(!QFile::exists(log));
        }
        // Cuatro rotaciones con keep = 3: quedan las tres últimas.
        QCOMPARE(readAll(log + ".1"), QByteArray(11, 'e'));
        QCOMPARE(readAll(log + ".2"), QByteArray(11, 'd'));
        QCOMPARE(readAll(log + ".3"), QByteArray(11, 'c'));
        QVERIFY(!QFile::exists(log + ".4"));
    }

    void applicationMessagesGoToTheFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("logs/buho.log");
        previousCalls = 0;
        QtMessageHandler before = qInstallMessageHandler(previousHandler);
        {
            AppLog log(path, 300, 2);
            QVERIFY(log.isOpen());
            qInfo("arranque");
            qWarning("puerto COM3 no responde");
            qCritical("fallo de escritura");
            const QByteArray text = readAll(path);
            QVERIFY(text.contains("[I] arranque\n"));
            QVERIFY(text.contains("[W] puerto COM3 no responde\n"));
            QVERIFY(text.contains("[E] fallo de escritura\n"));
            QVERIFY(QRegularExpression(R"(^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d{3}Z \[I\])").match(QString::fromUtf8(text)).hasMatch());
            QCOMPARE(previousCalls, 3);   // el manejador anterior sigue recibiéndolos
            for (int i = 0; i < 20; ++i)
                qInfo("línea %d para pasar del límite", i);
            QVERIFY(QFile::exists(path + ".1"));   // rotó en marcha
            QVERIFY(QFileInfo(path).size() <= 300 + 100);
        }
        qInfo("después");   // ya no va al archivo
        QVERIFY(!readAll(path).contains("después"));
        QCOMPARE(previousCalls, 24);
        qInstallMessageHandler(before);
    }
};

QTEST_GUILESS_MAIN(TestLogging)
#include "tst_logging.moc"
