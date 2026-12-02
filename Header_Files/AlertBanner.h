#ifndef ALERTBANNER_H
#define ALERTBANNER_H

#include <QFrame>

class NotificationCenter;
class QLabel;
class QPushButton;

// Franja de aviso (Etapa 4, UI-02, UI-06): muestra la notificación sin reconocer
// más grave, con icono, nivel, origen, texto y acción sugerida, y un botón para
// reconocerla. Oculta cuando no hay avisos ni críticos pendientes.
class AlertBanner : public QFrame {
    Q_OBJECT

public:
    explicit AlertBanner(NotificationCenter* center, QWidget* parent = nullptr);

    QString text() const;   // diagnóstico y pruebas

private:
    void refresh();

    NotificationCenter* m_center = nullptr;
    quint64 m_shownId = 0;
    QLabel* m_label = nullptr;
    QLabel* m_more = nullptr;
    QPushButton* m_ack = nullptr;
};

#endif // ALERTBANNER_H
