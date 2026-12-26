#ifndef QRLABEL_H
#define QRLABEL_H

#include "core/flight/QrCode.h"

#include <QWidget>

// Código QR dibujado a tamaño entero de módulo, siempre negro sobre blanco con su
// margen (en el tema oscuro también: así lo leen los teléfonos).
class QrLabel : public QWidget {
    Q_OBJECT

public:
    explicit QrLabel(QWidget* parent = nullptr);
    void setText(const QString& text);   // vacío o demasiado largo: no dibuja nada
    bool isValid() const { return m_code.size() > 0; }
    QSize sizeHint() const override { return {180, 180}; }
    QSize minimumSizeHint() const override { return {140, 140}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString m_text;
    QrCode m_code;
};

#endif // QRLABEL_H
