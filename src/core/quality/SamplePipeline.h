#ifndef SAMPLEPIPELINE_H
#define SAMPLEPIPELINE_H

#include "core/quality/DataCleaner.h"
#include "core/telemetry/SensorData.h"
#include "core/telemetry/TelemetryParser.h"

#include <QByteArray>

#include <string>

// Capas 1 y 2 del pipeline de datos (ADR-0004): una línea recibida -> muestra
// parseada -> muestra validada (con sus marcas de calidad).
//
// Es el ÚNICO camino de una línea a una muestra: lo usan la adquisición en vivo
// (AcquisitionWorker) y el reproceso de un raw.log (SessionTools::reprocess).
// Por eso el mismo raw.log con las mismas reglas da el mismo samples.csv.
struct PipelineResult {
    ParseStatus status = ParseStatus::Empty;
    std::string errorDetail;   // para errores_sensores.csv (vacío si no hay errores)
    bool accepted() const { return status == ParseStatus::Ok; }
};

// `payload` es la línea sin el '\n' final. `sample` ya lleva seq y tiempos de
// recepción; si la línea es válida se rellenan sus campos y sus marcas.
PipelineResult validateLine(const QByteArray& payload, SensorData& sample, DataCleaner& cleaner);

#endif // SAMPLEPIPELINE_H
