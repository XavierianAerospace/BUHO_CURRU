#include "core/quality/SamplePipeline.h"

PipelineResult validateLine(const QByteArray& payload, SensorData& sample, DataCleaner& cleaner)
{
    PipelineResult result;
    result.status = parseTelemetryLine(payload, sample).status;
    if (result.accepted())
        result.errorDetail = cleaner.assess(sample);   // marca; no cambia ningún valor
    return result;
}
