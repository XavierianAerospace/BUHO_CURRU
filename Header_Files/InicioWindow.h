#ifndef INICIOWINDOW_H
#define INICIOWINDOW_H

#include "ExternalViewers.h"

#include <QWidget>
#include <QCheckBox>
#include <QPushButton>
#include <QLabel>
#include <QHBoxLayout>

class WindowManager;

// Ventana de inicio: qué abrir. Desde la Etapa 2 no lanza procesos: comprueba que
// los visores elegidos existen y entrega la selección a la raíz de composición,
// que los arranca supervisados (ADR-0007) cuando ya escucha la telemetría.
class InicioWindow : public QWidget {
    Q_OBJECT

public:
    struct Seleccion {
        bool abrir2D = false;
        bool abrir3D = false;
        bool abrirVuelo = false;
        QString visor;   // visor encontrado (vacío: no se abre); muestra el mapa 3D y la actitud
    };

    explicit InicioWindow(WindowManager* windows, QWidget* parent = nullptr);

signals:
    void iniciar(const InicioWindow::Seleccion& seleccion);

private slots:
    void checkSelection();

private:
    QCheckBox* check2D;
    QCheckBox* check3D;
    QCheckBox* checkPy;
    QCheckBox* checkFlight;
    QPushButton* btnIniciar;
    QPushButton* btnExit;
    QLabel* gifLabel;
    WindowManager* m_wm = nullptr;

    void setupStyle();
};

#endif // INICIOWINDOW_H
