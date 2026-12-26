#ifndef FLIGHTANALYSIS_H
#define FLIGHTANALYSIS_H

#include "core/flight/FlightTracker.h"

#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include <algorithm>
#include <utility>

// Análisis de un vuelo guardado: informe PDF, exportación a KML y comparación.
// Pasa el archivo por el mismo FlightTracker que el modo vuelo en vivo, así que da
// las mismas fases y máximos. No modifica nada.
struct FlightAnalysis {
    struct Point {
        double t = 0.0;             // s desde el despegue (o desde la primera muestra)
        double height = FlightState::kNaN;
        double verticalSpeed = FlightState::kNaN;
        double pressure = FlightState::kNaN;
        double temperature = FlightState::kNaN;
        double pitch = FlightState::kNaN;
        double roll = FlightState::kNaN;
        bool positionKnown = false;
        GeoMath::Point position;
    };

    QString error;                  // vacío: se pudo leer
    QString path;
    QString name;                   // carpeta de la sesión o nombre del archivo
    QString sessionId;
    QString operatorName;
    QDateTime startUtc;             // primera muestra; no válida si el archivo no la trae
    QVector<Point> points;
    qint64 samples = 0;
    int skippedRows = 0;
    double durationS = 0.0;
    double zeroS = 0.0;             // reloj del t = 0 de las gráficas (despegue o primera muestra)
    bool assumedRate = false;       // sin hora de recepción: tiempos supuestos a 5 Hz
    QMap<QString, int> invalid;     // por campo: muestras fuera de rango
    QMap<QString, int> suspect;     // por campo: muestras dudosas
    qint64 packetsLost = -1;        // -1: la trama no lleva contador
    double minBatteryV = FlightState::kNaN;
    double minRssiDbm = FlightState::kNaN;
    FlightState state;              // al final del archivo
    std::vector<FlightEvent> events;

    // Tramo que interesa dibujar: de 10 s antes del despegue a 30 s después del
    // aterrizaje. Sin él, dos horas en la rampa dejan el vuelo en unos píxeles.
    std::pair<double, double> window() const
    {
        const double first = points.isEmpty() ? 0.0 : points.first().t;
        const double last = points.isEmpty() ? 0.0 : points.last().t;
        if (!flew())
            return {first, last};
        double end = last;
        for (const FlightEvent& e : events)
            if (e.type == FlightEvent::Type::Landing)
                end = std::min(last, e.tPlusS + 30.0);
        return {std::max(first, -10.0), end};
    }

    bool ok() const { return error.isEmpty(); }
    bool flew() const { return std::isfinite(state.liftoffS); }
};

namespace FlightFiles {

// Lee y analiza un samples.csv, una grabación o un CSV anterior.
FlightAnalysis analyze(const QString& path, const FlightRules& rules = FlightRules());

// Trayectoria, rampa, apogeo y aterrizaje para Google Earth. Las alturas son
// relativas al terreno de la rampa (relativeToGround).
bool writeKml(const FlightAnalysis& flight, const QString& outFile, QString* error);

// Exportación CSV de una simulación de OpenRocket («Exportar datos»): columnas de
// tiempo y altitud (y velocidad vertical si está), con sus unidades en el
// encabezado («# Time (s),Altitude (m),...») y separador coma, punto y coma,
// espacio o tabulador. Unidades admitidas: s, ms; m, ft, km, mi; m/s, ft/s, km/h, mph.
FlightAnalysis readOpenRocket(const QString& path);

// Cualquiera de los dos: reconoce una exportación de OpenRocket por su encabezado.
FlightAnalysis load(const QString& path, const FlightRules& rules = FlightRules());

} // namespace FlightFiles

#endif // FLIGHTANALYSIS_H
