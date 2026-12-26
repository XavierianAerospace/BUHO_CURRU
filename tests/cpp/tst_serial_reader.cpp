// SerialReader real (src/infrastructure/serial) en un hilo propio — Etapa 2.
//
// Las demás pruebas usan un doble de SerialReader. Esta usa el adaptador real con
// QSerialPort como lo usa la aplicación desde la Etapa 2: creado en el hilo
// principal, movido al hilo de adquisición y abierto allí. Abre un puerto que no
// existe (nunca COM3): debe fallar con un mensaje legible, sin avisos de Qt por
// uso entre hilos, y destruirse en su hilo. Con hardware real (desconexión del
// USB, datos a 200 Hz) queda pendiente de validación.
#include "infrastructure/serial/SerialReader.h"

#include <QPointer>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QThread>
#include <QtTest>

namespace {

#ifdef Q_OS_WIN
const char* const kMissingPort = "BUHO_NO_EXISTE";
#else
const char* const kMissingPort = "/dev/buho_no_existe";
#endif

} // namespace

class TestSerialReader : public QObject
{
    Q_OBJECT

private slots:
    // Cualquier aviso de Qt (p. ej. "Cannot create children for a parent that
    // is in a different thread") hace fallar la prueba.
    void init() { QTest::failOnWarning(QRegularExpression(".")); }

    void realPortOpensAndClosesInsideTheAcquisitionThread()
    {
        QThread thread;
        thread.setObjectName("adquisicion");
        auto* reader = new SerialReader;   // en el hilo principal, como en la aplicación
        reader->moveToThread(&thread);
        connect(&thread, &QThread::finished, reader, &QObject::deleteLater);
        QPointer<SerialReader> alive(reader);
        thread.start();

        int fatalErrors = 0;
        connect(reader, &SerialReader::linkError, reader,
                [&fatalErrors](const QString&, bool fatal) { fatalErrors += fatal ? 1 : 0; });

        bool opened = true;
        bool openAfter = true;
        bool reopened = true;
        QString error;
        QMetaObject::invokeMethod(reader, [&] {
            opened = reader->start(QString::fromLatin1(kMissingPort), 115200);
            openAfter = reader->isOpen();
            error = reader->errorString();
            reopened = reader->start(QString::fromLatin1(kMissingPort), 9600);   // reintento
            reader->stop();
        }, Qt::BlockingQueuedConnection);

        QVERIFY(!opened);
        QVERIFY(!openAfter);
        QVERIFY(!reopened);
        QVERIFY2(!error.isEmpty(), "sin mensaje de error");
        qInfo("abrir %s: \"%s\"; errores fatales notificados: %d",
              kMissingPort, qPrintable(error), fatalErrors);

        thread.quit();
        QVERIFY(thread.wait(5000));
        QTRY_VERIFY(!alive);   // destruido en su hilo (QThread::finished -> deleteLater)
    }

    void virtualPairDeliversPartialAndOversizedLines()
    {
        const QString rx = qEnvironmentVariable("BUHO_SERIAL_TEST_RX");
        const QString tx = qEnvironmentVariable("BUHO_SERIAL_TEST_TX");
        if (rx.isEmpty() || tx.isEmpty())
            QSKIP("Prueba opcional: indique un par serie virtual libre en BUHO_SERIAL_TEST_RX y BUHO_SERIAL_TEST_TX");
        QVERIFY(rx != tx);

        QSerialPort sender(tx);
        sender.setBaudRate(115200);
        QVERIFY2(sender.open(QIODevice::WriteOnly), qPrintable(sender.errorString()));
        QThread thread;
        auto* reader = new SerialReader;
        reader->moveToThread(&thread);
        connect(&thread, &QThread::finished, reader, &QObject::deleteLater);
        const auto stop = qScopeGuard([&] { thread.quit(); thread.wait(5000); });
        thread.start();
        bool opened = false;
        QString error;
        QMetaObject::invokeMethod(reader, [&] {
            opened = reader->start(rx, 115200);
            error = reader->errorString();
        }, Qt::BlockingQueuedConnection);
        QVERIFY2(opened, qPrintable(error));
        QSignalSpy lines(reader, &SerialReader::dataReceived);
        QSignalSpy discarded(reader, &SerialReader::lineTooLong);
        QCOMPARE(sender.write("ABC"), qint64(3));
        QVERIFY(sender.waitForBytesWritten(2000));
        QTest::qWait(50);
        QCOMPARE(lines.count(), 0);
        const QByteArray rest = "\r\n" + QByteArray(4096, 'x') + "\nDEF\n";
        QCOMPARE(sender.write(rest), qint64(rest.size()));
        QTRY_COMPARE_WITH_TIMEOUT(lines.count(), 2, 5000);
        QCOMPARE(lines.at(0).at(0).toByteArray(), QByteArray("ABC\r\n"));
        QCOMPARE(lines.at(1).at(0).toByteArray(), QByteArray("DEF\n"));
        QCOMPARE(discarded.count(), 1);
        QMetaObject::invokeMethod(reader, &SerialReader::stop, Qt::BlockingQueuedConnection);
    }
};

QTEST_GUILESS_MAIN(TestSerialReader)
#include "tst_serial_reader.moc"
