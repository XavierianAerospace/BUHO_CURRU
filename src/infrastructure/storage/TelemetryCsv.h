#ifndef TELEMETRYCSV_H
#define TELEMETRYCSV_H

#include "core/telemetry/SensorData.h"

#include <QByteArray>
#include <QString>

#include <cstdint>
#include <string>
#include <vector>

// Formatos de archivo de telemetría (Etapa 1: DAT-02, DAT-07, DAT-09, DAT-11).
//
// samples.csv (sesión) y rec_*.csv (grabación) comparten el esquema v1
// (docs/04-Data/schemas/samples-v1.tableschema.json):
//   seq,t_rx_utc,t_rx_mono_ns,gps_date,gps_time,t_rel_s,lat,lon,sats,hdop,roll,
//   pitch,yaw,servo1,servo2,servo3,servo4,alt_rel_m,press_hpa,temp_c,invalid,
//   suspect,quality
// - números con la representación más corta que conserva el valor exacto
//   (lat/lon con todos sus decimales; antes 3);
// - fecha y hora GPS de cada muestra más la hora de recepción del PC;
// - un campo vacío es "sin dato"; los valores inválidos se guardan tal cual y
//   su nombre aparece en la columna invalid (dudosos: columna suspect);
// - quality (Etapa 3) da el motivo de cada marca: «yaw:rate_exceeded|lat:no_fix».
//   Los lectores buscan las columnas por nombre: los archivos de las Etapas 1 y
//   2, sin quality, se siguen leyendo.
//
// raw.log es la bitácora cruda: una fila por línea recibida, válida o no:
//   seq<TAB>t_rx_utc<TAB>t_rx_mono_ns<TAB>status<TAB>línea (bytes escapados)
namespace TelemetryCsv {

extern const char kSamplesHeader[];
extern const char kRawLogHeader[];
extern const char kErrorLogHeader[];   // errores_sensores.csv: mismo encabezado de siempre

std::string formatSample(const SensorData& d);
std::string formatRaw(uint64_t seq, int64_t rxUtcMs, int64_t rxMonoNs, const char* status,
                      const QByteArray& line);
std::string formatError(const SensorData& d, const std::string& detail);

// Escape reversible: \\ \t \r \n y \xHH para cualquier byte no imprimible o no ASCII.
std::string escapeRaw(const QByteArray& bytes);
QByteArray unescapeRaw(const std::string& text);

// ISO 8601 UTC con milisegundos (2026-11-21T15:30:12.345Z).
std::string isoUtc(int64_t msSinceEpoch);

enum class Format { Unknown, SamplesV1, LegacyCleanSession, Legacy17 };
const char* formatName(Format format);

struct ReadResult {
    Format format = Format::Unknown;
    std::vector<SensorData> rows;
    int skippedLines = 0;
    QString error;
};

// Lectura para "Ver antiguos": samples.csv y grabaciones v1, y los formatos
// anteriores a la Etapa 1 (clean_session_*.csv; rec_*.csv; raw_telemetry.csv y
// processed_telemetry.csv de 17 columnas, con o sin encabezado).
ReadResult readFile(const QString& path);

} // namespace TelemetryCsv

#endif // TELEMETRYCSV_H
