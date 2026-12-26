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
// Columnas añadidas al final cuando la trama es la ampliada (LinkData): batt_v,
// rssi_dbm, deploy, packet. Sin ellas el archivo es idéntico al de siempre.
extern const char kLinkColumns[];
extern const char kRawLogHeader[];
extern const char kErrorLogHeader[];   // errores_sensores.csv: mismo encabezado de siempre

std::string formatSample(const SensorData& d, bool withLink = false);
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
// Identificador estable (manifest.json): samples-v1, legacy-clean-session, legacy-17.
const char* formatId(Format format);

// Formato de 17 columnas anterior a la Etapa 1 (encabezado de raw_telemetry.csv),
// para exportar a las herramientas que lo esperan. Precisión completa; sin dato
// o inválido -> vacío (con keepInvalid, el valor recibido).
extern const char kLegacy17Header[];
std::string formatLegacy17(const SensorData& d, bool keepInvalid);

// Contenido leído de un CSV de telemetría: formato detectado, filas y líneas descartadas.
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

// Lo mismo fila a fila, sin cargar el archivo (Etapa 3: reproducción de sesiones
// largas, conversor y exportación). readFile() lo usa.
class Reader {
public:
    enum class ReadStatus { Row, Yield, End };
    static constexpr int kMaxLineBytes = 64 * 1024;
    Reader();
    ~Reader();
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    // Abre el archivo y reconoce el formato; false (con error()) si no puede.
    bool open(const QString& path);
    Format format() const { return m_format; }
    QString error() const { return m_error; }
    // Siguiente fila legible; false al final. Las ilegibles se saltan y se cuentan.
    bool next(SensorData& s);
    // Lectura incremental: cada fragmento leído gasta una unidad del presupuesto.
    // Una fila que supera kMaxLineBytes se descarta incluso si no lleva LF.
    ReadStatus nextWithin(SensorData& s, int& chunksLeft);
    int skippedLines() const { return m_skipped; }
    // Progreso de la lectura (bytes).
    qint64 bytesRead() const;
    qint64 totalBytes() const;

private:
    ReadStatus nextLine(QString& line, int& chunksLeft);

    struct State;
    State* m = nullptr;
    Format m_format = Format::Unknown;
    QString m_error;
    int m_skipped = 0;
};

} // namespace TelemetryCsv

#endif // TELEMETRYCSV_H
