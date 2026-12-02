#ifndef BUHO_INFRASTRUCTURE_LOGGING_APPLOG_H
#define BUHO_INFRASTRUCTURE_LOGGING_APPLOG_H

#include <QFile>
#include <QMutex>
#include <QString>
#include <QtGlobal>

// Registros con rotación por tamaño (Etapa 7; TC-DIST-07; Documento 13 §4:
// «rotación por tamaño, p. ej. 5 × 10 MB»).
namespace LogFiles {

constexpr qint64 kDefaultMaxBytes = 10 * 1024 * 1024;
constexpr int kDefaultKeep = 5;

// Si `path` ocupa más de `maxBytes`, lo renombra a path.1 (path.1 pasa a
// path.2, …) y descarta el que pasaría de path.<keep>. false si no pudo
// renombrar.
bool rotateIfLarger(const QString& path, qint64 maxBytes = kDefaultMaxBytes, int keep = kDefaultKeep);

} // namespace LogFiles

// Registro de la aplicación: lo que se escribe con qDebug, qInfo, qWarning y
// qCritical va también a un archivo (antes no quedaba en ningún sitio: la
// aplicación no tiene consola). Una línea por mensaje con hora UTC y nivel; se
// vacía en cada línea y rota al pasar de `maxBytes`. Mientras existe el objeto
// está instalado como manejador de mensajes de Qt (el anterior sigue
// recibiendo los mensajes); al destruirse se restaura el anterior. Se crea en
// main(): no es un singleton.
class AppLog {
public:
    explicit AppLog(const QString& path, qint64 maxBytes = LogFiles::kDefaultMaxBytes,
                    int keep = LogFiles::kDefaultKeep);
    ~AppLog();
    AppLog(const AppLog&) = delete;
    AppLog& operator=(const AppLog&) = delete;

    bool isOpen() const { return m_file.isOpen(); }
    QString path() const { return m_path; }

private:
    static void handler(QtMsgType type, const QMessageLogContext& context, const QString& message);
    void write(QtMsgType type, const QString& message);
    bool open();

    QString m_path;
    qint64 m_maxBytes;
    int m_keep;
    QFile m_file;
    QMutex m_mutex;
    QtMessageHandler m_previous = nullptr;
};

#endif // BUHO_INFRASTRUCTURE_LOGGING_APPLOG_H
