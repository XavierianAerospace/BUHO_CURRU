#include "core/session/SessionClock.h"

#include <QTime>

SessionClock::SessionClock(QObject* parent, int tickMs, int signalTimeoutMs) : QObject(parent)
{
    m_tick.setInterval(tickMs);
    m_timeout.setInterval(signalTimeoutMs);
    m_timeout.setSingleShot(true);

    connect(&m_tick, &QTimer::timeout, this, [this]() {
        ++m_elapsed;
        emit elapsedChanged(m_elapsed);
    });
    connect(&m_timeout, &QTimer::timeout, this, [this]() {
        m_tick.stop();
        m_lost = true;
        emit signalLostChanged(true);
    });
}

void SessionClock::onSample()
{
    m_timeout.start();   // reinicia la ventana de pérdida de señal
    if (!m_startedAt.isValid()) {
        m_startedAt = QDateTime::currentDateTime();
        m_elapsed = 0;
        m_tick.start();
        emit started(m_startedAt);
        emit elapsedChanged(m_elapsed);
    } else if (!m_tick.isActive()) {
        m_tick.start();   // señal recuperada: se reanuda donde iba
    }
    if (m_lost) {
        m_lost = false;
        emit signalLostChanged(false);
    }
}

void SessionClock::reset()
{
    m_tick.stop();
    m_timeout.stop();
    m_elapsed = 0;
    m_startedAt = QDateTime();
    const bool wasLost = m_lost;
    m_lost = false;
    if (wasLost)
        emit signalLostChanged(false);
    emit elapsedChanged(0);
}

QString SessionClock::format(int seconds)
{
    return QTime(0, 0).addSecs(seconds).toString("hh:mm:ss");
}
