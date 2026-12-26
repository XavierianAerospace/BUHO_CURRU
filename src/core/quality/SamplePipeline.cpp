#include "core/quality/SamplePipeline.h"

PipelineResult validateLine(const QByteArray& payload, SensorData& sample, DataCleaner& cleaner, CrcPolicy* crc)
{
    PipelineResult result;
    SensorData parsed = sample;
    const ParseResult line = parseTelemetryLine(payload, parsed);
    result.status = line.status;
    if (crc && result.accepted()) {
        if (line.checksum) {
            crc->expected = true;
            crc->missing = 0;
        } else if (crc->expected) {
            if (++crc->missing < CrcPolicy::kMaxMissing)
                result.status = ParseStatus::ChecksumError;
            else
                *crc = CrcPolicy();
        }
    }
    if (result.accepted())
        sample = parsed;
    if (result.accepted())
        result.errorDetail = cleaner.assess(sample);   // marca; no cambia ningún valor
    return result;
}
