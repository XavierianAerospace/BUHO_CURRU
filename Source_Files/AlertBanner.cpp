#include "AlertBanner.h"

#include "NotificationCenter.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>

AlertBanner::AlertBanner(NotificationCenter* center, QWidget* parent) : QFrame(parent), m_center(center)
{
    setProperty("role", "banner");
    setAccessibleName(QCoreApplication::translate("AlertBanner", "Avisos"));
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(8, 4, 8, 4);
    m_label = new QLabel(this);
    m_label->setWordWrap(true);
    m_label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_more = new QLabel(this);
    m_more->setProperty("role", "muted");
    m_ack = new QPushButton(QCoreApplication::translate("AlertBanner", "Reconocer"), this);
    m_ack->setToolTip(QCoreApplication::translate("AlertBanner", "Marca el aviso como visto (sigue en Diagnóstico)"));
    lay->addWidget(m_label);
    lay->addWidget(m_more);
    lay->addWidget(m_ack);
    connect(m_ack, &QPushButton::clicked, this, [this] {
        if (m_shownId)
            m_center->acknowledge(m_shownId);
    });
    connect(m_center, &NotificationCenter::changed, this, &AlertBanner::refresh);
    refresh();
}

QString AlertBanner::text() const
{
    return isHidden() ? QString() : m_label->text();
}

void AlertBanner::refresh()
{
    const Notification n = m_center->mostRelevant();
    m_shownId = n.id;
    if (n.id == 0) {
        hide();
        return;
    }
    const QString level = n.level == Theme::Level::Crit ? QStringLiteral("crit") : QStringLiteral("warn");
    setProperty("level", level);
    m_label->setProperty("level", level);
    QString text = QStringLiteral("%1 %2 · %3: %4").arg(Theme::levelGlyph(n.level), Theme::levelName(n.level),
                                                        n.source, n.text);
    if (n.count > 1)
        text += QStringLiteral(" (×%1)").arg(n.count);
    if (!n.action.isEmpty())
        text += QStringLiteral(" — ") + n.action;
    m_label->setText(text);
    int others = 0;
    for (const Notification& o : m_center->all())
        others += (!o.acknowledged && o.id != n.id && (o.level == Theme::Level::Warn || o.level == Theme::Level::Crit)) ? 1 : 0;
    m_more->setText(others > 0 ? tr("y %1 más").arg(others) : QString());
    // Volver a aplicar el estilo tras cambiar las propiedades del nivel.
    for (QWidget* w : {static_cast<QWidget*>(this), static_cast<QWidget*>(m_label)}) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
    show();
}
