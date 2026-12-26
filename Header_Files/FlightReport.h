#ifndef FLIGHTREPORT_H
#define FLIGHTREPORT_H

#include "infrastructure/storage/FlightAnalysis.h"

#include <QCoreApplication>
#include <QString>

class QPainter;
class WindowManager;

// Informe del vuelo en PDF (A4): resumen, eventos, calidad de los datos y gráficas.
// Solo dice lo que está en el archivo: lo que falta es «—» y los datos inválidos se
// cuentan, no se esconden.
class FlightReport {
    Q_DECLARE_TR_FUNCTIONS(FlightReport)

public:
    static bool writePdf(const FlightAnalysis& flight, const QString& outFile, QString* error);
    // Analiza `source` y escribe el PDF o el KML; el resultado va a los avisos.
    static bool exportFlight(WindowManager* windows, const QString& source, const QString& outFile, bool pdf);
};

#endif // FLIGHTREPORT_H
