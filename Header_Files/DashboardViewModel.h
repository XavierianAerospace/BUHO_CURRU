#ifndef DASHBOARDVIEWMODEL_H
#define DASHBOARDVIEWMODEL_H

#include "core/flight/PhaseAlerts.h"
#include "core/quality/RangeChecker.h"
#include "core/session/Timeline.h"
#include "core/telemetry/SensorData.h"

#include <QString>
#include <QStringList>
#include <QVector>

#include <utility>

// Lógica de presentación de la ventana 2D (Etapa 2, COD-01).
//
// Antes estaba repartida en el constructor de Widget (543 líneas): qué gráficas
// hay, el texto de cada valor, el nivel de alerta, los rangos de los ejes, la
// ventana de tiempo y los textos de los indicadores. Aquí no hay widgets (solo
// QtCore): se prueba sin interfaz (tst_dashboard_viewmodel). Widget y
// ChartPanel solo dibujan lo que esto calcula.
// Familia de variables: decide el color de la gráfica (Etapa 4, Documento 8
// §3.1: el color codifica la familia, no la serie).
enum class ChartFamily { Attitude, Gnss, Environment, Actuators };

// Una gráfica de la ventana 2D: campo, textos, posición en la rejilla, familia
// (color) y decimales.
struct ChartSpec {
    SensorField field;
    QString name;      // nombre de la serie y de la leyenda: "Roll"
    QString yTitle;    // título del eje Y sin unidad: "Ángulo"
    QString unit;      // "°", "m", "hPa"...; vacío si no tiene (HDOP, satélites)
    int row;
    int column;
    ChartFamily family;
    int decimals;      // cifras decimales de la leyenda y del cursor
};

// Modelo de la ventana 2D (ver arriba): de cada muestra, qué se dibuja y qué se
// escribe. Sin widgets.
class DashboardViewModel {
public:
    // Las 10 gráficas en el orden de la rejilla (y de asignación de colores).
    static const QVector<ChartSpec>& charts();

    struct ChartUpdate {
        int chart;          // índice en charts()
        double t;           // eje X: segundos desde la primera muestra (t_rx_mono_ns), DAT-13
        double value;
        QString text;       // leyenda: "Roll: 2.500 °"
        int alertLevel;     // RangeChecker::AlertLevel
    };
    struct SampleUpdate {
        QVector<ChartUpdate> charts;   // solo los campos con dato válido (DAT-08)
        QStringList servos;            // servos 1 a 4: "45°" o "—"
        QString gpsDate;               // "—" si la trama no la trae
        QString packet;                // "Paquete: <texto que reciben los clientes TCP>"
    };

    void setRangeChecker(const RangeChecker& checker) { m_checker = checker; }
    // Fase del vuelo: las alertas dejan de medirse como en un aparato nivelado.
    void setFlight(const PhaseAlerts::Context& flight) { m_flight = flight; }
    // Calcula lo que muestra la ventana para una muestra.
    SampleUpdate onSample(const SensorData& sample);
    // "Reiniciar" o modo archivo: la siguiente muestra vuelve a t = 0.
    void reset() { m_timeline.reset(); m_flight = {}; }

    static QString emptyText(const ChartSpec& spec);              // "Roll: — °"
    static QString valueText(const ChartSpec& spec, double value);  // "Roll: 2.500 °"
    static QString hoverText(const ChartSpec& spec, double t, double value);
    // Título del eje Y: "Ángulo (°)", o solo "Satélites" si no hay unidad.
    static QString axisTitle(const ChartSpec& spec);
    static QString servoText(double value);                        // "45°" o "—"

    // Ventana de tiempo del deslizador: 5, 10, 20, 30, 40, 50, 60 s y 0 (= todo).
    static int windowSecondsAt(int sliderPosition);
    static QString windowLabel(int seconds);
    // Rango del eje X que termina en `last` con la ventana dada.
    static std::pair<double, double> xRange(double last, int windowSeconds);
    // Rango del eje Y tras un valor: el primero fija [v, v + 1]; después solo crece.
    static std::pair<double, double> yRangeWith(double min, double max, double value);

    // Indicador "Conexión" (UI-01): tramas en el último segundo.
    static QString rateText(int framesLastSecond, bool fileMode);
    // Indicador "Puerto" (COM-05).
    static QString linkText(int linkState, const QString& port);
    static QString reconfiguredText(const QString& port, bool opened);

private:
    RangeChecker m_checker;
    PhaseAlerts::Context m_flight;
    Timeline m_timeline;
};

#endif // DASHBOARDVIEWMODEL_H
