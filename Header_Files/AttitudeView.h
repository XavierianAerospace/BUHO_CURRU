#ifndef ATTITUDEVIEW_H
#define ATTITUDEVIEW_H

#include "Theme.h"
#include "core/telemetry/SensorData.h"

#include <QTransform>
#include <QWidget>

class QLabel;
class WindowManager;

// Horizonte artificial (Etapa 4, COD-02, ADR-0012: módulo Actitud nativo).
//
// Antes la actitud solo se veía en el visor Python (pyqtgraph), que hasta la
// Etapa 1 aplicaba los ángulos en el orden equivocado. Este indicador se dibuja
// con QPainter en la propia aplicación:
//   - el horizonte se desplaza con el cabeceo (morro arriba = horizonte abajo) y
//     gira en sentido contrario al alabeo (ala derecha abajo = el horizonte sube
//     por la derecha), como en un indicador de avión;
//   - escala de cabeceo cada 10°, arco de alabeo y rumbo numérico.
// Sin dato (NaN) se muestra en gris y con «—»: nunca un valor inventado.
// El modelo 3D del ADR (Qt Quick 3D) queda pendiente: el módulo no está
// instalado en el kit de Qt del equipo.
class AttitudeIndicator : public QWidget {
    Q_OBJECT

public:
    explicit AttitudeIndicator(QWidget* parent = nullptr);

    void setAttitude(double rollDeg, double pitchDeg);
    void setTheme(Theme::Mode mode);
    double roll() const { return m_roll; }
    double pitch() const { return m_pitch; }

    // Transformación de la escena del horizonte (coordenadas de pantalla, y
    // hacia abajo): el origen queda en el centro del horizonte y el eje x sobre
    // él. Pública para probar la convención sin pintar.
    static QTransform horizonTransform(double rollDeg, double pitchDeg, const QPointF& center, double pxPerDeg);

    QSize sizeHint() const override { return {360, 360}; }
    QSize minimumSizeHint() const override { return {200, 200}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    double m_roll = SensorData::kNaN;
    double m_pitch = SensorData::kNaN;
    Theme::Mode m_mode = Theme::Mode::Dark;
};

// Módulo Actitud: el indicador y los valores de roll, pitch y yaw (rumbo).
class AttitudeView : public QWidget {
    Q_OBJECT

public:
    explicit AttitudeView(WindowManager* windows, QWidget* parent = nullptr);

    AttitudeIndicator* indicator() const { return m_indicator; }
    QString valuesText() const;   // diagnóstico y pruebas

private:
    void onSample(const SensorData& sample);

    WindowManager* m_wm = nullptr;
    AttitudeIndicator* m_indicator = nullptr;
    QLabel* m_roll = nullptr;
    QLabel* m_pitch = nullptr;
    QLabel* m_yaw = nullptr;
};

#endif // ATTITUDEVIEW_H
