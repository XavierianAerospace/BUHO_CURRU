// ProcessSupervisor (src/infrastructure/process) — Etapa 2, ADR-0007 (COM-07, COM-10,
// COM-12).
//
// Antes el visor se lanzaba con waitForStarted() en el hilo de la interfaz, sin
// supervisión ni parada, y quedaba huérfano al cerrar la aplicación; los ffmpeg
// del video y el node.exe del mapa podían quedar vivos (hipótesis de la
// auditoría). Se usa un proceso auxiliar real (process_probe.cpp) que duerme,
// falla, termina de forma anómala, lanza nietos o hace de aplicación que muere
// de golpe.
#include "infrastructure/process/ProcessSupervisor.h"
#include "infrastructure/logging/AppLog.h"

#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <signal.h>
#endif

namespace {

const QString kProbe = QStringLiteral(BUHO_PROCESS_PROBE);

ProcessSupervisor::Spec probe(const QString& name, const QStringList& args)
{
    ProcessSupervisor::Spec spec;
    spec.name = name;
    spec.program = kProbe;
    spec.arguments = args;
    spec.stopGraceMs = 300;
    return spec;
}

bool processAlive(qint64 pid)
{
#ifdef Q_OS_WIN
    HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, DWORD(pid));
    if (!h)
        return false;
    const bool alive = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    CloseHandle(h);
    return alive;
#else
    return pid > 0 && ::kill(pid_t(pid), 0) == 0;
#endif
}

void killPid(qint64 pid)
{
#ifdef Q_OS_WIN
    if (HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, DWORD(pid))) {
        TerminateProcess(h, 9);
        CloseHandle(h);
    }
#else
    ::kill(pid_t(pid), SIGKILL);
#endif
}

qint64 readPid(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed().toLongLong() : 0;
}

// El auxiliar hace de aplicación (modo --host-*): devuelve el PID de su hijo.
qint64 runHost(const QString& mode, const QString& pidFile, int* exitCode)
{
    QProcess host;
    host.start(kProbe, {mode, pidFile});
    if (!host.waitForFinished(20000)) {
        host.kill();
        return 0;
    }
    *exitCode = host.exitCode();
    return readPid(pidFile);
}

QStringList detailsOf(const QSignalSpy& states, ProcessSupervisor::State state)
{
    QStringList out;
    for (const QList<QVariant>& args : states)
        if (args.at(1).toInt() == state)
            out << args.at(2).toString();
    return out;
}

} // namespace

class TestProcessSupervisor : public QObject
{
    Q_OBJECT

private slots:
    // COM-10: start() no espera al programa (antes, waitForStarted en la interfaz).
    void startDoesNotBlockAndReportsRunning()
    {
        ProcessSupervisor sup;
        QElapsedTimer t;
        t.start();
        QVERIFY(sup.start(probe("p", {"--sleep", "10000"})));
        QVERIFY2(t.elapsed() < 500, qPrintable(QString("start() tardó %1 ms").arg(t.elapsed())));
        QTRY_COMPARE(int(sup.state("p")), int(ProcessSupervisor::Running));
        QVERIFY(sup.processId("p") > 0);
        QVERIFY(!sup.start(probe("p", {"--sleep", "10"})));   // ya está en marcha
        sup.stop("p");
        QTRY_COMPARE(int(sup.state("p")), int(ProcessSupervisor::Stopped));
    }

    // Cerrar el visor es una decisión del usuario: no se reinicia.
    void normalExitIsFinalEvenWithRestartPolicy()
    {
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        auto spec = probe("p", {"--exit", "0"});
        spec.restart = ProcessSupervisor::RestartPolicy::OnFailure;
        sup.start(spec);
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), 0);
        QCOMPARE(finished.first().at(2).toBool(), false);
        QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Stopped));
        QCOMPARE(sup.restartCount("p"), 0);
    }

    void failureIsRestartedWithGrowingBackoffUpToTheLimit()
    {
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        QSignalSpy states(&sup, &ProcessSupervisor::stateChanged);
        auto spec = probe("p", {"--exit", "3"});
        spec.restart = ProcessSupervisor::RestartPolicy::OnFailure;
        spec.maxRestarts = 2;
        spec.initialBackoffMs = 100;
        QElapsedTimer t;
        t.start();
        sup.start(spec);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QVERIFY(t.elapsed() >= 300);   // 100 ms + 200 ms de espera
        QCOMPARE(sup.restartCount("p"), 2);
        QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Failed));
        QCOMPARE(finished.first().at(2).toBool(), true);
        const QStringList restarts = detailsOf(states, ProcessSupervisor::Restarting);
        QCOMPARE(restarts.size(), 2);
        QVERIFY2(restarts[0].contains("código 3") && restarts[0].contains("en 100 ms"), qPrintable(restarts[0]));
        QVERIFY2(restarts[1].contains("en 200 ms"), qPrintable(restarts[1]));
        QVERIFY(sup.lastError("p").contains("código 3"));
    }

    void abnormalTerminationIsAFailure()
    {
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        sup.start(probe("p", {"--crash"}));
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(2).toBool(), true);
        QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Failed));
    }

    // Un programa que no existe se informa y no se reintenta.
    void startFailureIsReportedAndNotRetried()
    {
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        auto spec = probe("p", {});
        spec.program = QStringLiteral("C:/no/existe/buho-visor.exe");
        spec.restart = ProcessSupervisor::RestartPolicy::OnFailure;
        sup.start(spec);
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(2).toBool(), true);
        QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Failed));
        QVERIFY(!sup.lastError("p").isEmpty());
        QTest::qWait(300);
        QCOMPARE(sup.restartCount("p"), 0);
    }

    // El auxiliar es de consola: terminate() (WM_CLOSE) no le llega y, pasada la
    // gracia, se mata.
    void stopKillsAfterTheGracePeriod()
    {
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        QTemporaryDir tmp;
        const QString ready = tmp.filePath("listo");
        sup.start(probe("p", {"--stubborn", ready}));   // no atiende terminate(): hay que matarlo
        QTRY_COMPARE(int(sup.state("p")), int(ProcessSupervisor::Running));
        QTRY_VERIFY(QFile::exists(ready));   // ya ignora la petición de cierre
        const qint64 pid = sup.processId("p");
        QElapsedTimer t;
        t.start();
        sup.stop("p");
        QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Stopping));
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(t.elapsed() >= 250);
        QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Stopped));
        QCOMPARE(finished.first().at(2).toBool(), false);
        QTRY_VERIFY(!processAlive(pid));
    }

    void stopDuringTheBackoffCancelsTheRestart()
    {
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        auto spec = probe("p", {"--exit", "3"});
        spec.restart = ProcessSupervisor::RestartPolicy::OnFailure;
        spec.initialBackoffMs = 1500;
        sup.start(spec);
        QTRY_COMPARE(int(sup.state("p")), int(ProcessSupervisor::Restarting));
        sup.stop("p");
        QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Stopped));
        QCOMPARE(finished.count(), 1);
        QTest::qWait(2000);
        QCOMPARE(sup.restartCount("p"), 1);   // no hubo un segundo arranque
        QCOMPARE(int(sup.state("p")), int(ProcessSupervisor::Stopped));
    }

    void stopAllStopsEverythingWithinTheGrace()
    {
        ProcessSupervisor sup;
        sup.start(probe("a", {"--sleep", "60000"}));
        sup.start(probe("b", {"--sleep", "60000"}));
        QTRY_COMPARE(int(sup.state("a")), int(ProcessSupervisor::Running));
        QTRY_COMPARE(int(sup.state("b")), int(ProcessSupervisor::Running));
        const qint64 a = sup.processId("a");
        const qint64 b = sup.processId("b");
        QElapsedTimer t;
        t.start();
        sup.stopAll();
        QVERIFY2(t.elapsed() < 3000, qPrintable(QString("%1 ms").arg(t.elapsed())));
        QCOMPARE(int(sup.state("a")), int(ProcessSupervisor::Stopped));
        QCOMPARE(int(sup.state("b")), int(ProcessSupervisor::Stopped));
        QTRY_VERIFY(!processAlive(a) && !processAlive(b));
    }

    void logFileReceivesStdoutAndStderr()
    {
        QTemporaryDir tmp;
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        auto spec = probe("p", {"--echo", "hola"});
        spec.logFile = tmp.filePath("logs/p.log");   // la carpeta se crea
        sup.start(spec);
        QTRY_COMPARE(finished.count(), 1);
        sup.start(spec);
        QTRY_COMPARE(finished.count(), 2);
        QFile log(spec.logFile);
        QVERIFY(log.open(QIODevice::ReadOnly));
        const QByteArray content = log.readAll();
        QCOMPARE(content.count("hola (stderr)"), 2);   // se añade, no se sobrescribe
        QCOMPARE(content.count("hola\n") + content.count("hola\r\n"), 2);
    }

    void processWarningsReachTheApplicationAndRemainInTheLog()
    {
        QTemporaryDir tmp;
        ProcessSupervisor sup;
        QSignalSpy warnings(&sup, &ProcessSupervisor::warningReported);
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        auto spec = probe("mapa", {"--echo", "BUHO_WARNING Sin teselas"});
        spec.logFile = tmp.filePath("mapa.log");
        spec.reportWarnings = true;
        QVERIFY(sup.start(spec));
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(warnings.count(), 2);  // la sonda escribe la línea en ambos canales
        QVERIFY(warnings.contains({QString("mapa"), QString("Sin teselas")}));
        QFile log(spec.logFile);
        QVERIFY(log.open(QIODevice::ReadOnly));
        QCOMPARE(log.readAll().count("BUHO_WARNING Sin teselas"), 2);
    }

    // TC-DIST-07: un registro que pasó del límite se rota antes de arrancar.
    void bigLogFileIsRotatedBeforeStarting()
    {
        QTemporaryDir tmp;
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        auto spec = probe("p", {"--echo", "nuevo"});
        spec.logFile = tmp.filePath("p.log");
        {
            QFile old(spec.logFile);
            QVERIFY(old.open(QIODevice::WriteOnly));
            old.write(QByteArray(int(LogFiles::kDefaultMaxBytes + 1), 'x'));
        }
        sup.start(spec);
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(QFileInfo(spec.logFile + ".1").size(), LogFiles::kDefaultMaxBytes + 1);
        QFile log(spec.logFile);
        QVERIFY(log.open(QIODevice::ReadOnly));
        QVERIFY(log.readAll().contains("nuevo"));
        QVERIFY(log.size() < 1000);
    }

    // COM-12: al detenerlo muere todo su árbol, no solo el proceso directo.
    void stoppingKillsTheWholeProcessTree()
    {
#ifndef Q_OS_WIN
        QSKIP("Job Objects: solo Windows");
#endif
        QTemporaryDir tmp;
        const QString pidFile = tmp.filePath("nieto.pid");
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        sup.start(probe("p", {"--spawn-grandchild", pidFile}));
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(pidFile), 10000);
        const qint64 grandchild = readPid(pidFile);
        QVERIFY(processAlive(grandchild));
        sup.stop("p");
        QTRY_COMPARE(finished.count(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(!processAlive(grandchild), 5000);
    }

    // COM-12: si el hijo termina y deja un nieto solo (npx -> node), el nieto muere.
    void orphanedGrandchildDiesWhenTheChildEnds()
    {
#ifndef Q_OS_WIN
        QSKIP("Job Objects: solo Windows");
#endif
        QTemporaryDir tmp;
        const QString pidFile = tmp.filePath("nieto.pid");
        ProcessSupervisor sup;
        QSignalSpy finished(&sup, &ProcessSupervisor::finished);
        sup.start(probe("p", {"--spawn-grandchild-exit", pidFile}));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QCOMPARE(finished.first().at(2).toBool(), false);
        const qint64 grandchild = readPid(pidFile);
        QVERIFY(grandchild > 0);
        QTRY_VERIFY_WITH_TIMEOUT(!processAlive(grandchild), 5000);
    }

    // COM-10: el visor supervisado muere con la aplicación aunque esta termine
    // de golpe (sin aboutToQuit ni destructores).
    void supervisedChildDiesWithAnAbruptlyClosedApp()
    {
#ifndef Q_OS_WIN
        QSKIP("Job Objects: solo Windows");
#endif
        QTemporaryDir tmp;
        int code = 0;
        const qint64 child = runHost("--host-supervisor", tmp.filePath("hijo.pid"), &code);
        QCOMPARE(code, 3);
        QVERIFY(child > 0);
        QTRY_VERIFY_WITH_TIMEOUT(!processAlive(child), 5000);
    }

    // COM-07: los ffmpeg del video se lanzan con un QProcess suelto; con la
    // aplicación en su Job Object mueren con ella.
    void bareChildDiesWithTheApplicationJob()
    {
#ifndef Q_OS_WIN
        QSKIP("Job Objects: solo Windows");
#endif
        QTemporaryDir tmp;
        int code = 0;
        const qint64 child = runHost("--host-job", tmp.filePath("hijo.pid"), &code);
        QCOMPARE(code, 3);
        QVERIFY(child > 0);
        QTRY_VERIFY_WITH_TIMEOUT(!processAlive(child), 5000);
    }

    // Control: como antes de la Etapa 2 (sin Job Object ni supervisor) el hijo
    // queda huérfano. Demuestra que las dos pruebas anteriores distinguen.
    void withoutJobsTheChildIsOrphaned_control()
    {
#ifndef Q_OS_WIN
        QSKIP("Job Objects: solo Windows");
#endif
        QTemporaryDir tmp;
        int code = 0;
        const qint64 child = runHost("--host-legacy", tmp.filePath("hijo.pid"), &code);
        QCOMPARE(code, 3);
        QVERIFY(child > 0);
        QTest::qWait(1000);
        const bool orphan = processAlive(child);
        killPid(child);
        QVERIFY2(orphan, "sin Job Object el hijo debía seguir vivo");
    }
};

QTEST_GUILESS_MAIN(TestProcessSupervisor)
#include "tst_process_supervisor.moc"
