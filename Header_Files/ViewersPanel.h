#ifndef VIEWERSPANEL_H
#define VIEWERSPANEL_H

#include <QHash>
#include <QWidget>

#include <functional>

class ProcessSupervisor;
class QLabel;
class QPushButton;

// Módulo Visores (Etapa 4; Documento 8 §5.4): el visor FRECCIA_XAE (actitud 3D
// con su modelo .stl y mapa 2D) y el mapa offline Cesium, procesos externos
// supervisados (ADR-0007). Desde aquí se inician y se detienen sin volver a la
// ventana de inicio, y se ve su estado. Integrar el mapa dentro de la
// aplicación es la fase pendiente de ADR-0005.
class ViewersPanel : public QWidget {
    Q_OBJECT

public:
    // `start(name)` lanza «visor» o «mapa»; devuelve el motivo si no se pudo.
    ViewersPanel(ProcessSupervisor* processes, std::function<QString(const QString&)> start, QWidget* parent = nullptr);

    QString stateText(const QString& name) const;
    bool startViewer(const QString& name);
    void stopViewer(const QString& name);

private:
    void refresh();

    ProcessSupervisor* m_processes = nullptr;
    std::function<QString(const QString&)> m_start;
    QHash<QString, QLabel*> m_states;
    QHash<QString, QPushButton*> m_startButtons;
    QHash<QString, QPushButton*> m_stopButtons;
    QLabel* m_message = nullptr;
};

#endif // VIEWERSPANEL_H
