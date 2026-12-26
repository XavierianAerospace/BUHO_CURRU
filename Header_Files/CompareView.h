#ifndef COMPAREVIEW_H
#define COMPAREVIEW_H

#include "infrastructure/storage/FlightAnalysis.h"

#include <QWidget>

#include <array>

class QChart;
class QChartView;
class QLabel;
class QTableWidget;
class WindowManager;

// Compara dos vuelos, alineados por el despegue: dos sesiones, o una sesión y una
// simulación exportada de OpenRocket. Superpone altura y velocidad vertical y
// resume las diferencias. Ventana aparte: no toca la adquisición en curso.
class CompareView : public QWidget {
    Q_OBJECT

public:
    explicit CompareView(WindowManager* windows, QWidget* parent = nullptr);

    // Carga el vuelo A (0) o B (1); false, con el motivo en la ventana, si no se puede.
    bool load(int slot, const QString& path);
    QString cell(int row, int column) const;   // tabla resumen (pruebas)
    QString message() const;

private:
    void choose(int slot);
    void redraw();

    WindowManager* m_wm = nullptr;
    std::array<FlightAnalysis, 2> m_flights;
    std::array<QLabel*, 2> m_names{};
    QChartView* m_height = nullptr;
    QChartView* m_speed = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_message = nullptr;
};

#endif // COMPAREVIEW_H
