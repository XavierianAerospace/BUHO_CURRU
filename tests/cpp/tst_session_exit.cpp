// DAT-03 — Etapa 1: cerrar la aplicación ya no pierde la sesión.
//
// En la Etapa 0 esta prueba fijaba el defecto: al salir sin destruir los objetos
// el CSV de sesión quedaba en 0 bytes. Ahora SensorManager cierra sus archivos en
// aboutToQuit y los vacía cada segundo; desde la Etapa 2 lo hace en el hilo de
// adquisición, que se detiene y se espera antes de salir. Se ejecuta buho_exit_probe en un proceso
// aparte y se revisan los archivos cuando ya terminó:
//   - cierre normal (QCoreApplication::quit): archivos completos;
//   - cierre forzado tras 1,5 s: lo vaciado por el temporizador está en disco.
#include "BuhoTestSupport.h"

#include <QProcess>
#include <QtTest>

using namespace buho_test;

namespace {

bool runProbe(const Workspace& ws, const QStringList& args, int expectedExitCode)
{
    QProcess probe;
    probe.setWorkingDirectory(ws.work());
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("BUHO_DATA_DIR", ws.dataDir());
    probe.setProcessEnvironment(env);
    probe.start(QStringLiteral(BUHO_EXIT_PROBE), args);
    if (!probe.waitForFinished(30000) || probe.exitStatus() != QProcess::NormalExit
        || probe.exitCode() != expectedExitCode) {
        qWarning() << "buho_exit_probe:" << probe.errorString() << probe.exitCode()
                   << probe.readAllStandardError();
        return false;
    }
    return true;
}

} // namespace

class TestSessionExit : public QObject
{
    Q_OBJECT

private slots:
    void normalQuitLeavesCompleteFiles()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QVERIFY(runProbe(ws, {}, 0));
        const QFileInfoList sessions = ws.sessions();
        QCOMPARE(sessions.size(), 1);
        const QString dir = sessions.first().absoluteFilePath();
        QCOMPARE(readLines(dir + "/samples.csv").size(), 4);   // encabezado + 3
        QCOMPARE(readLines(dir + "/raw.log").size(), 4);
    }

    void forcedExitKeepsWhatWasFlushed()
    {
        Workspace ws;
        QVERIFY(ws.isValid());
        QVERIFY(runProbe(ws, {"--crash"}, 3));
        const QFileInfoList sessions = ws.sessions();
        QCOMPARE(sessions.size(), 1);
        QCOMPARE(readLines(sessions.first().absoluteFilePath() + "/samples.csv").size(), 4);
    }
};

QTEST_GUILESS_MAIN(TestSessionExit)
#include "tst_session_exit.moc"
