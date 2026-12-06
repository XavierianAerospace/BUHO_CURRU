// Proceso auxiliar de tst_process_supervisor (Etapa 2, ADR-0007).
//
//   --sleep <ms>                  duerme y termina con 0
//   --exit <código>               termina con ese código
//   --crash                       termina de forma anómala (abort)
//   --echo <texto>                escribe el texto en stdout y en stderr y termina con 0
//   --spawn-grandchild <archivo>  lanza un nieto independiente (--sleep 60000), escribe
//                                 su PID en <archivo> y duerme 60 s (como npx -> node)
//   --spawn-grandchild-exit <arch> igual, pero termina enseguida y deja al nieto solo
//   --host-supervisor <archivo>   hace de aplicación con un hijo (--sleep 60000) lanzado
//                                 por ProcessSupervisor; escribe el PID del hijo y termina
//                                 de golpe con std::_Exit(3), sin ninguna limpieza
//   --host-job <archivo>          igual, con la aplicación en su Job Object y el hijo
//                                 lanzado con un QProcess suelto (así lanza ffmpeg el video)
//   --host-legacy <archivo>       igual, sin Job Object ni supervisor, como antes de la
//                                 Etapa 2 (control: el hijo queda huérfano)
#include "infrastructure/process/ProcessSupervisor.h"

#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QThread>
#include <QTimer>

#include <csignal>
#include <cstdio>
#include <cstdlib>

namespace {

bool writePid(const QString& path, qint64 pid)
{
    QFile f(path + ".tmp");
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QByteArray::number(pid));
    f.close();
    QFile::remove(path);
    return QFile::rename(path + ".tmp", path);   // el lector nunca ve un archivo a medias
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    const QString mode = args.value(1);
    const QString value = args.value(2);
    const QString self = QCoreApplication::applicationFilePath();

    if (mode == "--sleep") {
        QThread::msleep(value.toULong());
        return 0;
    }
    // Como --sleep, pero sin atender la petición de cierre: en Windows un proceso
    // de consola ya no la atiende; en Linux, terminate() es SIGTERM y lo terminaría.
    // <archivo>: se escribe cuando ya ignora la petición, para que la prueba no la
    // envíe antes (en Linux, un SIGTERM temprano lo terminaría igual).
    if (mode == "--stubborn") {
#ifndef Q_OS_WIN
        std::signal(SIGTERM, SIG_IGN);
#endif
        writePid(value, QCoreApplication::applicationPid());
        QThread::msleep(60000);
        return 0;
    }
    if (mode == "--exit")
        return value.toInt();
    if (mode == "--crash")
        std::abort();
    if (mode == "--echo") {
        std::fprintf(stdout, "%s\n", qPrintable(value));
        std::fprintf(stderr, "%s (stderr)\n", qPrintable(value));
        return 0;
    }
    if (mode == "--spawn-grandchild" || mode == "--spawn-grandchild-exit") {
        qint64 pid = 0;
        if (!QProcess::startDetached(self, {"--sleep", "60000"}, QString(), &pid) || !writePid(value, pid))
            return 2;
        if (mode == "--spawn-grandchild")
            QThread::msleep(60000);
        return 0;   // --spawn-grandchild-exit: el nieto queda solo (como node tras npx)
    }
    if (mode == "--host-supervisor") {
        ProcessSupervisor supervisor;
        QObject::connect(&supervisor, &ProcessSupervisor::stateChanged, &app,
                         [&](const QString& name, int state, const QString&) {
                             if (state == ProcessSupervisor::Running) {
                                 writePid(value, supervisor.processId(name));
                                 std::_Exit(3);   // como un cierre forzado de la aplicación
                             }
                         });
        ProcessSupervisor::Spec spec;
        spec.name = "hijo";
        spec.program = self;
        spec.arguments = {"--sleep", "60000"};
        supervisor.start(spec);
        return app.exec();
    }
    if (mode == "--host-job" || mode == "--host-legacy") {
        if (mode == "--host-job") {
            QString error;
            if (!ProcessSupervisor::installKillOnCloseJob(&error)) {
                std::fprintf(stderr, "sin Job Object: %s\n", qPrintable(error));
                return 4;
            }
        }
        auto* child = new QProcess(&app);   // como InicioWindow antes de la Etapa 2
        child->start(self, {"--sleep", "60000"});
        if (!child->waitForStarted(5000) || !writePid(value, child->processId()))
            return 2;
        std::_Exit(3);
    }
    std::fprintf(stderr, "modo desconocido: %s\n", qPrintable(mode));
    return 64;
}
