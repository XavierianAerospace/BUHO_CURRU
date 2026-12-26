#ifndef TELEMETRYPARSER_H
#define TELEMETRYPARSER_H

#include "core/telemetry/SensorData.h"

#include <QByteArray>

// Parser estricto de la trama serie (Etapa 1, DAT-08).
//
// Formato: CSV de 15 o 17 campos (presión y temperatura opcionales), o la trama
// ampliada de 21 (batería, señal, recuperación y número de trama; ICD §2.3). Con
// otro número de campos los adicionales se ignoran, como antes. Cualquiera de ellas
// puede terminar en «*HHHH», el CRC-16/CCITT-FALSE de lo anterior al asterisco: si
// no coincide, la línea se rechaza con ChecksumError. A diferencia del parser anterior, un campo
// que no se puede convertir NO se transforma en 0: la línea completa se rechaza
// con estado ParseError y queda registrada en la bitácora cruda.
enum class ParseStatus { Ok, Empty, Incomplete, ParseError, ChecksumError };

// Resultado de interpretar una línea: estado y, si falló, el primer campo ilegible.
struct ParseResult {
    ParseStatus status = ParseStatus::Empty;
    int badField = -1;   // índice del primer campo ilegible (ParseError)
    bool checksum = false;   // la línea traía un CRC, y es correcto
};

// Rellena solo los campos medidos de `out` (no toca seq ni tiempos de recepción).
ParseResult parseTelemetryLine(const QByteArray& line, SensorData& out);

// CRC-16/CCITT-FALSE (polinomio 0x1021, inicio 0xFFFF): "123456789" -> 0x29B1.
quint16 telemetryCrc16(const QByteArray& bytes);

// "ok", "empty", "incomplete", "parse_error", "crc_error" (columna status de raw.log).
const char* parseStatusName(ParseStatus status);

#endif // TELEMETRYPARSER_H
