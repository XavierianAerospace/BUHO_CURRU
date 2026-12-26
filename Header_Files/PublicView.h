#ifndef PUBLICVIEW_H
#define PUBLICVIEW_H

#include <QPixmap>
#include <QWidget>

class FlightMonitor;
class QTimer;

// Pantalla para el público o la transmisión: fase, T+, altura y velocidad, muy
// grandes y sin controles. A pantalla completa en el segundo monitor si hay uno.
// Esc o doble clic la cierra; F11 alterna la pantalla completa.
class PublicView : public QWidget {
    Q_OBJECT

public:
    explicit PublicView(FlightMonitor* flight, QWidget* parent = nullptr);
    // En la pantalla que no ocupa `reference`; si solo hay una, en ventana.
    void showOnBestScreen(const QWidget* reference);

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    FlightMonitor* m_flight = nullptr;
    QPixmap m_logo;
    QTimer* m_repaint = nullptr;
};

#endif // PUBLICVIEW_H
