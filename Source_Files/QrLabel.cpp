#include "QrLabel.h"

#include <QPainter>

QrLabel::QrLabel(QWidget* parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
}

void QrLabel::setText(const QString& text)
{
    if (text == m_text)
        return;
    m_text = text;
    m_code = text.isEmpty() ? QrCode() : QrCode::encode(text.toUtf8());
    update();
}

void QrLabel::paintEvent(QPaintEvent*)
{
    if (!isValid())
        return;
    constexpr int quiet = 4;   // margen de la norma, en módulos
    const int cells = m_code.size() + 2 * quiet;
    const int module = std::max(1, std::min(width(), height()) / cells);
    const int side = module * cells;
    const QPoint origin((width() - side) / 2, (height() - side) / 2);
    QPainter p(this);
    p.fillRect(QRect(origin, QSize(side, side)), Qt::white);
    for (int y = 0; y < m_code.size(); ++y)
        for (int x = 0; x < m_code.size(); ++x)
            if (m_code.dark(x, y))
                p.fillRect(origin.x() + (x + quiet) * module, origin.y() + (y + quiet) * module, module, module, Qt::black);
}
