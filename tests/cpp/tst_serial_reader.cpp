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
};

QTEST_GUILESS_MAIN(TestSerialReader)
#include "tst_serial_reader.moc"
