#include "infrastructure/process/ProcessSupervisor.h"
#include "infrastructure/logging/AppLog.h"

#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#include <tlhelp32.h>
#endif

namespace {

#ifdef Q_OS_WIN
QString lastWindowsError()
{
    const DWORD code = GetLastError();
    wchar_t* buffer = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, code, 0, reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    const QString text = buffer ? QString::fromWCharArray(buffer).trimmed() : QString();
    if (buffer)
        LocalFree(buffer);
    return QStringLiteral("%1 (error %2)").arg(text).arg(code);
}

// Job Object que mata a todos sus procesos cuando se cierra su último
// identificador. El identificador no es heredable: un hijo no lo mantiene vivo.
HANDLE createKillOnCloseJob()
{
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (!job)
        return nullptr;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info))) {
        CloseHandle(job);
        return nullptr;
    }
    return job;
}

qint64 creationTime(DWORD pid)
{
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h)
        return 0;
    FILETIME created{}, exited{}, kernel{}, user{};
    qint64 t = 0;
    if (GetProcessTimes(h, &created, &exited, &kernel, &user))
        t = (qint64(created.dwHighDateTime) << 32) | qint64(created.dwLowDateTime);
    CloseHandle(h);
    return t;
}

// Descendientes vivos de `root` según el proceso padre, creados después que él
// (así un PID reutilizado por otro proceso anterior no se confunde con un hijo).
QList<DWORD> descendants(DWORD root, qint64 rootCreated)
{
    QList<DWORD> out;
    if (!root || !rootCreated)
        return out;
    QMultiHash<DWORD, DWORD> children;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return out;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry))
        children.insert(entry.th32ParentProcessID, entry.th32ProcessID);
    CloseHandle(snapshot);
    QList<DWORD> pending{root};
    while (!pending.isEmpty()) {
        const DWORD parent = pending.takeFirst();
        const QList<DWORD> kids = children.values(parent);
        for (DWORD kid : kids) {
            if (kid == root || out.contains(kid) || creationTime(kid) < rootCreated)
                continue;
            out << kid;
            pending << kid;
        }
    }
    return out;
}

void terminateAll(const QList<DWORD>& pids)
{
    for (DWORD pid : pids) {
        if (HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid)) {
            TerminateProcess(h, 1);
            CloseHandle(h);
        }
    }
}
#endif

QString describeExit(int exitCode, QProcess::ExitStatus status)
{
    return status == QProcess::CrashExit ? QStringLiteral("terminó de forma anómala")
                                         : QStringLiteral("terminó con código %1").arg(exitCode);
}

} // namespace

bool ProcessSupervisor::installKillOnCloseJob(QString* error)
{
#ifdef Q_OS_WIN
    HANDLE job = createKillOnCloseJob();
    if (!job) {
        if (error) *error = lastWindowsError();
        return false;
    }
    if (!AssignProcessToJobObject(job, GetCurrentProcess())) {
        if (error) *error = lastWindowsError();
        CloseHandle(job);
        return false;
    }
    // El identificador no se cierra: lo cierra el sistema cuando la aplicación
    // termina (normalmente o no) y en ese momento mueren todos sus procesos hijos.
    return true;
#else
    if (error) *error = QStringLiteral("los Job Objects solo existen en Windows");
    return false;
#endif
}

ProcessSupervisor::ProcessSupervisor(QObject* parent) : QObject(parent) {}

ProcessSupervisor::~ProcessSupervisor()
{
    stopAll();
    for (Entry* e : std::as_const(m_entries)) {
        releaseJob(*e);
        delete e;
    }
}

ProcessSupervisor::Entry* ProcessSupervisor::find(const QString& name)
{
    return m_entries.value(name, nullptr);
}

const ProcessSupervisor::Entry* ProcessSupervisor::find(const QString& name) const
{
    return m_entries.value(name, nullptr);
}

bool ProcessSupervisor::start(const Spec& spec)
{
    Entry* e = find(spec.name);
    if (e && e->state != Stopped && e->state != Failed)
        return false;
    if (!e) {
        e = new Entry;
        e->restartTimer = new QTimer(this);
        e->restartTimer->setSingleShot(true);
        e->graceTimer = new QTimer(this);
        e->graceTimer->setSingleShot(true);
        const QString name = spec.name;
        connect(e->restartTimer, &QTimer::timeout, this, [this, name] {
            if (Entry* x = find(name))
                launch(*x);
        });
        connect(e->graceTimer, &QTimer::timeout, this, [this, name] {
            if (Entry* x = find(name))
                killTree(*x);
        });
        m_entries.insert(spec.name, e);
    }
    e->spec = spec;
    e->restarts = 0;
    e->backoffMs = spec.initialBackoffMs;
    e->stopping = false;
    e->lastError.clear();
    launch(*e);
    return true;
}

void ProcessSupervisor::launch(Entry& e)
{
    if (e.process) {
        e.process->deleteLater();   // instancia anterior, ya terminada
        e.process = nullptr;
    }
    releaseJob(e);

    auto* p = new QProcess(this);
    e.process = p;
    e.pendingOutput.clear();
    p->setProgram(e.spec.program);
    p->setArguments(e.spec.arguments);
    p->setProcessEnvironment(e.spec.environment);
    if (!e.spec.workingDirectory.isEmpty())
        p->setWorkingDirectory(e.spec.workingDirectory);
    if (!e.spec.logFile.isEmpty()) {
        QDir().mkpath(QFileInfo(e.spec.logFile).absolutePath());
        // TC-DIST-07: antes crecía sin límite (se añade en cada arranque).
        LogFiles::rotateIfLarger(e.spec.logFile);
    }
    const QString name = e.spec.name;
    if (e.spec.reportWarnings) {
        p->setProcessChannelMode(QProcess::MergedChannels);
        connect(p, &QProcess::readyReadStandardOutput, this, [this, name, p] { readOutput(name, p); });
    } else if (!e.spec.logFile.isEmpty()) {
        p->setProcessChannelMode(QProcess::MergedChannels);
        p->setStandardOutputFile(e.spec.logFile, QIODevice::Append);
    } else {
        p->setStandardOutputFile(QProcess::nullDevice());
        p->setStandardErrorFile(QProcess::nullDevice());
    }

    connect(p, &QProcess::started, this, [this, name, p] {
        Entry* x = find(name);
        if (!x || x->process != p)
            return;
#ifdef Q_OS_WIN
        // Job propio: al detenerlo, o cuando termine, muere todo su árbol (COM-12).
        HANDLE job = createKillOnCloseJob();
        HANDLE handle = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, DWORD(p->processId()));
        if (job && handle && AssignProcessToJobObject(job, handle)) {
            x->job = job;
        } else {
            qWarning() << "ProcessSupervisor:" << name << "sin Job Object propio:" << lastWindowsError();
            if (job)
                CloseHandle(job);
        }
        if (handle)
            CloseHandle(handle);
        x->rootPid = p->processId();
        x->rootCreated = creationTime(DWORD(x->rootPid));
#endif
        setState(*x, Running, QStringLiteral("PID %1").arg(p->processId()));
    });
    connect(p, &QProcess::errorOccurred, this, [this, name, p](QProcess::ProcessError error) {
        Entry* x = find(name);
        if (!x || x->process != p)
            return;
        x->lastError = p->errorString();
        if (error == QProcess::FailedToStart)
            onStartFailed(name);
    });
    connect(p, &QProcess::finished, this, [this, name, p](int exitCode, QProcess::ExitStatus status) {
        Entry* x = find(name);
        if (!x || x->process != p)
            return;
        if (x->spec.reportWarnings)
            readOutput(name, p);
        onFinished(name, exitCode, status);
    });

    setState(e, Starting, e.spec.program);
    p->start();   // sin waitForStarted: no bloquea la interfaz (COM-10)
}

void ProcessSupervisor::readOutput(const QString& name, QProcess* process)
{
    Entry* e = find(name);
    if (!e || e->process != process)
        return;
    const QByteArray bytes = process->readAllStandardOutput();
    if (bytes.isEmpty())
        return;
    QFile log(e->spec.logFile);
    if (!e->spec.logFile.isEmpty() && log.open(QIODevice::WriteOnly | QIODevice::Append))
        log.write(bytes);

    constexpr qsizetype maxLine = 1024;
    const QByteArray prefix = "BUHO_WARNING ";
    QStringList warnings;
    qsizetype offset = 0;
    while (offset < bytes.size()) {
        const qsizetype newline = bytes.indexOf('\n', offset);
        const qsizetype end = newline < 0 ? bytes.size() : newline;
        e->pendingOutput.append(bytes.constData() + offset, qMin(end - offset, maxLine + 1 - e->pendingOutput.size()));
        if (newline < 0)
            break;
        if (e->pendingOutput.size() <= maxLine && e->pendingOutput.startsWith(prefix)) {
            const QString message = QString::fromUtf8(e->pendingOutput.mid(prefix.size())).simplified();
            if (!message.isEmpty() && warnings.size() < 8 && !warnings.contains(message))
                warnings.append(message);
        }
        e->pendingOutput.clear();
        offset = end + 1;
    }
    for (const QString& message : warnings)
        emit warningReported(name, message);
}

QString ProcessSupervisor::environmentValue(const QString& name, const QString& key) const
{
    const Entry* entry = find(name);
    return entry ? entry->spec.environment.value(key) : QString();
}

void ProcessSupervisor::onStartFailed(const QString& name)
{
    Entry* e = find(name);
    if (!e)
        return;
    // Un programa que no existe o no se puede ejecutar no se reintenta.
    e->graceTimer->stop();
    e->stopping = false;
    releaseJob(*e);
    setState(*e, Failed, e->lastError);
    emit finished(name, -1, true);
}

void ProcessSupervisor::onFinished(const QString& name, int exitCode, QProcess::ExitStatus status)
{
    Entry* e = find(name);
    if (!e)
        return;
    e->graceTimer->stop();
    releaseJob(*e);   // mata lo que quede de su árbol (p. ej. un node.exe lanzado por npx)

    if (e->stopping) {
        e->stopping = false;
        setState(*e, Stopped, QStringLiteral("detenido"));
        emit finished(name, exitCode, false);
        return;
    }
    const bool failed = status == QProcess::CrashExit || exitCode != 0;
    const QString detail = describeExit(exitCode, status);
    if (failed && e->spec.restart == RestartPolicy::OnFailure && e->restarts < e->spec.maxRestarts) {
        ++e->restarts;
        setState(*e, Restarting, QStringLiteral("%1; reinicio %2 de %3 en %4 ms")
                                     .arg(detail).arg(e->restarts).arg(e->spec.maxRestarts).arg(e->backoffMs));
        e->restartTimer->start(e->backoffMs);
        e->backoffMs = qMin(e->backoffMs * 2, e->spec.maxBackoffMs);
        return;
    }
    if (failed)
        e->lastError = detail;
    setState(*e, failed ? Failed : Stopped, detail);
    emit finished(name, exitCode, failed);
}

void ProcessSupervisor::stop(const QString& name)
{
    Entry* e = find(name);
    if (!e)
        return;
    e->restartTimer->stop();
    if (!e->process || e->process->state() == QProcess::NotRunning) {
        if (e->state == Restarting || e->state == Starting) {
            setState(*e, Stopped, QStringLiteral("detenido"));
            emit finished(name, 0, false);
        }
        return;
    }
    e->stopping = true;
    setState(*e, Stopping, QStringLiteral("pidiendo que termine"));
    e->process->terminate();   // Windows: WM_CLOSE a sus ventanas
    e->graceTimer->start(e->spec.stopGraceMs);
}

void ProcessSupervisor::stopAll()
{
    // Primero se pide a todos que terminen; luego se espera (bloquea: es para el
    // cierre de la aplicación) y se mata el árbol de los que sigan vivos.
    int grace = 0;
    for (Entry* e : std::as_const(m_entries)) {
        e->restartTimer->stop();
        if (e->process && e->process->state() != QProcess::NotRunning) {
            e->stopping = true;
            setState(*e, Stopping, QStringLiteral("cierre de la aplicación"));
            e->process->terminate();
            grace = qMax(grace, e->spec.stopGraceMs);
        }
    }
    QElapsedTimer elapsed;
    elapsed.start();
    for (Entry* e : std::as_const(m_entries)) {
        if (!e->process || e->process->state() == QProcess::NotRunning)
            continue;
        const int left = qMax(0, grace - int(elapsed.elapsed()));
        if (!e->process->waitForFinished(left)) {
            killTree(*e);
            if (!e->process->waitForFinished(1000))
                qWarning() << "ProcessSupervisor:" << e->spec.name << "no terminó tras matarlo";
        }
    }
}

void ProcessSupervisor::killTree(Entry& e)
{
#ifdef Q_OS_WIN
    // Se anotan los descendientes antes de matar: los que escaparon del Job
    // Object (p. ej. los hijos de un Python de Microsoft Store, medido con
    // TileServer-GL) se terminan uno a uno.
    const QList<DWORD> tree = descendants(DWORD(e.rootPid), e.rootCreated);
    if (e.job)
        TerminateJobObject(HANDLE(e.job), 1);   // el proceso y todos sus descendientes
#endif
    if (e.process && e.process->state() != QProcess::NotRunning)
        e.process->kill();
#ifdef Q_OS_WIN
    terminateAll(tree);
#endif
}

void ProcessSupervisor::releaseJob(Entry& e)
{
#ifdef Q_OS_WIN
    // Lo que quede de su árbol (p. ej. un node.exe lanzado por npx) muere: por el
    // Job Object y, si escapó de él, por la búsqueda por proceso padre.
    terminateAll(descendants(DWORD(e.rootPid), e.rootCreated));
    e.rootPid = 0;
    e.rootCreated = 0;
    if (e.job) {
        CloseHandle(HANDLE(e.job));   // KILL_ON_JOB_CLOSE: mueren los que quedaran
        e.job = nullptr;
    }
#else
    Q_UNUSED(e);
#endif
}

void ProcessSupervisor::setState(Entry& e, State state, const QString& detail)
{
    e.state = state;
    emit stateChanged(e.spec.name, int(state), detail);
}

ProcessSupervisor::State ProcessSupervisor::state(const QString& name) const
{
    const Entry* e = find(name);
    return e ? e->state : Stopped;
}

qint64 ProcessSupervisor::processId(const QString& name) const
{
    const Entry* e = find(name);
    return (e && e->process) ? e->process->processId() : 0;
}

int ProcessSupervisor::restartCount(const QString& name) const
{
    const Entry* e = find(name);
    return e ? e->restarts : 0;
}

QString ProcessSupervisor::lastError(const QString& name) const
{
    const Entry* e = find(name);
    return e ? e->lastError : QString();
}
