#include "NotificationCenter.h"

#include <QDebug>

NotificationCenter::NotificationCenter(QObject* parent) : QObject(parent) {}

quint64 NotificationCenter::post(Theme::Level level, const QString& source, const QString& text,
                                 const QString& action)
{
    // También al registro: nada se pierde si nadie mira la pantalla.
    qInfo().noquote() << QString("[%1] %2: %3").arg(Theme::levelName(level), source, text);
    for (int i = int(m_items.size()) - 1; i >= 0; --i) {
        Notification& n = m_items[i];
        if (n.source != source || n.acknowledged)
            continue;
        if (n.text == text && n.level == level) {
            ++n.count;
            n.time = QDateTime::currentDateTime();
            emit changed();
            return n.id;
        }
        break;   // la última del mismo origen es distinta: notificación nueva
    }
    Notification n;
    n.id = m_nextId++;
    n.time = QDateTime::currentDateTime();
    n.level = level;
    n.source = source;
    n.text = text;
    n.action = action;
    m_items.append(n);
    while (m_items.size() > kMaxKept)
        m_items.removeFirst();
    emit changed();
    return n.id;
}

void NotificationCenter::acknowledge(quint64 id)
{
    for (Notification& n : m_items) {
        if (n.id == id && !n.acknowledged) {
            n.acknowledged = true;
            emit changed();
            return;
        }
    }
}

void NotificationCenter::acknowledgeAll()
{
    bool any = false;
    for (Notification& n : m_items) {
        any = any || !n.acknowledged;
        n.acknowledged = true;
    }
    if (any)
        emit changed();
}

int NotificationCenter::unacknowledgedCount() const
{
    int count = 0;
    for (const Notification& n : m_items)
        count += n.acknowledged ? 0 : 1;
    return count;
}

Notification NotificationCenter::mostRelevant() const
{
    Notification best;
    for (const Notification& n : m_items) {
        if (n.acknowledged || n.level == Theme::Level::Ok || n.level == Theme::Level::Off)
            continue;
        if (best.id == 0 || int(n.level) > int(best.level) || (n.level == best.level && n.time >= best.time))
            best = n;
    }
    return best;
}
