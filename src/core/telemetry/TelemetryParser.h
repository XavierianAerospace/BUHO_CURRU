#ifndef TELEMETRYPARSER_H
#define TELEMETRYPARSER_H

#include "core/telemetry/SensorData.h"

#include <QByteArray>

// Parser estricto de la trama serie (Etapa 1, DAT-08).
//
// Formato: CSV de 15 o 17 campos (presión y temperatura opcionales); los campos
// adicionales se ignoran, como antes. A diferencia del parser anterior, un campo
// que no se puede convertir NO se transforma en 0: la línea completa se rechaza
// con estado ParseError y queda registrada en la bitácora cruda.
enum class ParseStatus { Ok, Empty, Incomplete, ParseError };

// Resultado de interpretar una línea: estado y, si falló, el primer campo ilegible.
struct ParseResult {
    ParseStatus status = ParseStatus::Empty;
    int badField = -1;   // índice del primer campo ilegible (ParseError)
};

// Rellena solo los campos medidos de `out` (no toca seq ni tiempos de recepción).
ParseResult parseTelemetryLine(const QByteArray& line, SensorData& out);

// "ok", "empty", "incomplete", "parse_error" (columna status de raw.log).
const char* parseStatusName(ParseStatus status);

#endif // TELEMETRYPARSER_H
