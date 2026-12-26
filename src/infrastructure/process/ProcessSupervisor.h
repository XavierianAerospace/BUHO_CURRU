#ifndef PROCESSSUPERVISOR_H
#define PROCESSSUPERVISOR_H

#include <QHash>
#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

class QTimer;

// Supervisor de procesos externos (Etapa 2, ADR-0007; COM-07, COM-10, COM-12).
//
// Antes el visor se lanzaba con waitForStarted() en el hilo de la interfaz, sin
// argumentos ni supervisión, y nadie lo detenía: quedaba huérfano al cerrar la
// aplicación. Ahora cada proceso externo (visor, mapa offline) se arranca sin
// bloquear, se reinicia con espera creciente si termina mal (según su política),
// se detiene con un plazo de gracia y su salida queda en un archivo de registro.
//
// En Windows:
//   - installKillOnCloseJob() mete a la aplicación en un Job Object con
//     KILL_ON_JOB_CLOSE: todos sus hijos y nietos (también ffmpeg y node) mueren
//     con ella aunque termine de forma anómala;
//   - cada proceso supervisado va además en su propio Job Object: al detenerlo, o
//     cuando termina, muere todo su árbol (p. ej. el node.exe que lanza npx).
// En otros sistemas solo se termina el proceso directo.
class ProcessSupervisor : public QObject {
    Q_OBJECT

public:
    enum State { Stopped = 0, Starting = 1, Running = 2, Restarting = 3, Stopping = 4, Failed = 5 };
    enum class RestartPolicy {
        Never,     // una salida, normal o no, es definitiva
        OnFailure  // se reinicia si termina con código != 0 o de forma anómala
    };

    struct Spec {
        QString name;   // identificador único: "visor", "mapa"
        QString program;
        QStringList arguments;
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        QString workingDirectory;
        RestartPolicy restart = RestartPolicy::Never;
        int maxRestarts = 3;
        int initialBackoffMs = 1000;
        int maxBackoffMs = 8000;
        int stopGraceMs = 3000;   // tras terminate(), plazo antes de matarlo
        QString logFile;          // stdout y stderr (vacío: se descartan)
        bool reportWarnings = false;  // líneas BUHO_WARNING de los procesos propios
    };

    explicit ProcessSupervisor(QObject* parent = nullptr);
    ~ProcessSupervisor() override;   // stopAll()

    // Windows: Job Object con KILL_ON_JOB_CLOSE para este proceso. Se llama una
    // vez al arrancar la aplicación. Devuelve false (con el motivo) si no se pudo.
    static bool installKillOnCloseJob(QString* error = nullptr);

    // No bloquea. false si ya hay un proceso con ese nombre en marcha.
    bool start(const Spec& spec);
    // Detiene sin reinicio: terminate() y, pasada la gracia, muerte del árbol.
    void stop(const QString& name);
    // Detiene todos a la vez y espera como máximo la mayor de las gracias (+1 s).
    // Para el cierre de la aplicación (aboutToQuit).
    void stopAll();

    State state(const QString& name) const;
    qint64 processId(const QString& name) const;
    int restartCount(const QString& name) const;
    QString lastError(const QString& name) const;
    QString environmentValue(const QString& name, const QString& key) const;
    QStringList names() const { return m_entries.keys(); }

signals:
    void stateChanged(const QString& name, int state, const QString& detail);
    void warningReported(const QString& name, const QString& message);
    // Fin definitivo (sin más reinicios): salida normal, detención, fallo al
    // arrancar o reintentos agotados.
    void finished(const QString& name, int exitCode, bool failed);

private:
    struct Entry {
        Spec spec;
        QProcess* process = nullptr;
        QTimer* restartTimer = nullptr;
        QTimer* graceTimer = nullptr;
        void* job = nullptr;   // HANDLE del Job Object del árbol (Windows)
        qint64 rootPid = 0;    // proceso directo y su hora de creación: para
        qint64 rootCreated = 0;   // reconocer a sus descendientes fuera del Job
        State state = Stopped;
        int restarts = 0;
        int backoffMs = 1000;
        bool stopping = false;
        QString lastError;
        QByteArray pendingOutput;
    };

    void launch(Entry& e);
    void onFinished(const QString& name, int exitCode, QProcess::ExitStatus status);
    void onStartFailed(const QString& name);
    void readOutput(const QString& name, QProcess* process);
    void setState(Entry& e, State state, const QString& detail);
    void killTree(Entry& e);
    void releaseJob(Entry& e);
    Entry* find(const QString& name);
    const Entry* find(const QString& name) const;

    QHash<QString, Entry*> m_entries;
};

#endif // PROCESSSUPERVISOR_H
