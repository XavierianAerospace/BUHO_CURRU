#include "infrastructure/logging/AppLog.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>

#include <atomic>

namespace LogFiles {

bool rotateIfLarger(const QString& path, qint64 maxBytes, int keep)
{
    const QFileInfo info(path);
    if (!info.exists() || info.size() <= maxBytes)
        return true;
    keep = std::max(keep, 1);
    QFile::remove(path + QStringLiteral(".%1").arg(keep));
    for (int i = keep - 1; i >= 1; --i) {
        const QString from = path + QStringLiteral(".%1").arg(i);
        if (QFile::exists(from) && !QFile::rename(from, path + QStringLiteral(".%1").arg(i + 1)))
            return false;
    }
    return QFile::rename(path, path + QStringLiteral(".1"));
}

} // namespace LogFiles

namespace {

// La API de Qt (qInstallMessageHandler) es una función C sin contexto: el
// registro activo se guarda aquí mientras existe el objeto que lo creó.
std::atomic<AppLog*> g_active{nullptr};

const char* levelText(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg: return "D";
    case QtInfoMsg: return "I";
    case QtWarningMsg: return "W";
    case QtCriticalMsg: return "E";
    case QtFatalMsg: return "F";
    }
    return "?";
}

} // namespace

AppLog::AppLog(const QString& path, qint64 maxBytes, int keep)
    : m_path(path), m_maxBytes(maxBytes), m_keep(keep)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    LogFiles::rotateIfLarger(m_path, m_maxBytes, m_keep);
    if (!open())
        return;
    g_active.store(this);
    m_previous = qInstallMessageHandler(&AppLog::handler);
}

AppLog::~AppLog()
{
    if (g_active.load() == this) {
        qInstallMessageHandler(m_previous);
        g_active.store(nullptr);
    }
}

bool AppLog::open()
{
    m_file.setFileName(m_path);
    // Sin QIODevice::Text: las líneas terminan en LF en todas las plataformas.
    return m_file.open(QIODevice::WriteOnly | QIODevice::Append);
}

void AppLog::handler(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    AppLog* log = g_active.load();
    if (!log)
        return;
    log->write(type, message);
    if (log->m_previous)
        log->m_previous(type, context, message);
}

void AppLog::write(QtMsgType type, const QString& message)
{
    QMutexLocker lock(&m_mutex);
    if (!m_file.isOpen())
        return;
    const QByteArray line = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs).toUtf8() + " [" + levelText(type)
                            + "] " + message.toUtf8() + "\n";
    m_file.write(line);
    m_file.flush();
    if (m_file.size() > m_maxBytes) {
        m_file.close();
        LogFiles::rotateIfLarger(m_path, m_maxBytes, m_keep);
        open();
    }
}
