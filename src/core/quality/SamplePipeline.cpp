#include "core/quality/SamplePipeline.h"

PipelineResult validateLine(const QByteArray& payload, SensorData& sample, DataCleaner& cleaner, bool* crcExpected)
{
    PipelineResult result;
    SensorData parsed = sample;
    const ParseResult line = parseTelemetryLine(payload, parsed);
    result.status = line.status;
    if (crcExpected && result.accepted()) {
        if (line.checksum)
            *crcExpected = true;
        else if (*crcExpected)
            result.status = ParseStatus::ChecksumError;
    }
    if (result.accepted())
        sample = parsed;
    if (result.accepted())
        result.errorDetail = cleaner.assess(sample);   // marca; no cambia ningún valor
    return result;
}
