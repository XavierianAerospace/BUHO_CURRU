#ifndef FITSCROLLAREA_H
#define FITSCROLLAREA_H

#include <QScrollArea>
#include <QVBoxLayout>

// Zona desplazable que solo se desplaza si el contenido no cabe en su tamaño
// MÍNIMO. QScrollArea, con una etiqueta de varias líneas dentro, reserva el tamaño
// PREFERIDO: en una ventana de 1280×720 las gráficas 2D salían enormes, con 4 de
// las 10 a la vista (visto el 2026-12-25).
class FitScrollArea : public QScrollArea {
public:
    explicit FitScrollArea(QWidget* content, QWidget* parent = nullptr) : QScrollArea(parent), m_content(content)
    {
        auto* holder = new QWidget();
        auto* layout = new FixedLayout(holder);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(content);
        setFrameShape(QFrame::NoFrame);
        setWidgetResizable(true);
        setWidget(holder);
    }

    QWidget* content() const { return m_content; }

private:
    QWidget* m_content = nullptr;
    struct FixedLayout : QVBoxLayout {
        using QVBoxLayout::QVBoxLayout;
        bool hasHeightForWidth() const override { return false; }
    };
};

#endif // FITSCROLLAREA_H
