// DAT-03: al cerrar la aplicación se pierde la sesión en curso.
//
// Ejecuta buho_exit_probe en un proceso aparte y comprueba el CSV de sesión
// después de que el proceso termina:
//   - como en producción (objeto nunca destruido): el archivo queda en 0 bytes
//   - control (reset + delete): encabezado + 3 filas
#include "BuhoTestSupport.h"

#include <QProcess>
#include <QtTest>

using namespace buho_test;

namespace {

QFileInfoList runProbe(const Workspace& ws, const QStringList& args)
{
    QProcess probe;
    probe.setWorkingDirectory(ws.work());
    probe.start(QStringLiteral(BUHO_EXIT_PROBE), args);
    if (!probe.waitForFinished(30000) || probe.exitStatus() != QProcess::NormalExit || probe.exitCode() != 0) {
        qWarning() << "buho_exit_probe falló:" << probe.errorString() << probe.readAllStandardError();
        return {};
    }
    return filesIn(ws.path("data"), "clean_session_*.csv");
}

} // namespace

class TestSessionExit : public QObject
{
    Q_OBJECT

private slots:
    void sessionIsLostWhenAppExitsWithoutClosing()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const QFileInfoList files = runProbe(ws, {});
        QCOMPARE(files.size(), 1);
        QCOMPARE(files.first().size(), qint64(0));
    }

    void sessionIsCompleteWhenClosedExplicitly()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        const QFileInfoList files = runProbe(ws, {"--close"});
        QCOMPARE(files.size(), 1);
        QCOMPARE(readLines(files.first().absoluteFilePath()).size(), 4);
    }
};

QTEST_GUILESS_MAIN(TestSessionExit)
#include "tst_session_exit.moc"
