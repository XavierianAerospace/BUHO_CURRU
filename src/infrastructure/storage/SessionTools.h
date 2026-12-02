#ifndef SESSIONTOOLS_H
#define SESSIONTOOLS_H

#include "core/quality/QualityRules.h"

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <cstdint>

class QFile;

// Herramientas sobre sesiones guardadas (Etapa 3, ADR-0004; TC-REG-02, DAT-14).
// Ninguna modifica la sesión de entrada: siempre crean una sesión o un archivo
// nuevos, y nunca sobrescriben uno existente.
namespace SessionTools {

// Una fila de raw.log.
struct RawLine {
    uint64_t seq = 0;
    int64_t rxUtcMs = 0;
    int64_t rxMonoNs = 0;
    QString status;
    QByteArray payload;   // bytes recibidos, sin escape
};

// raw.log fila a fila, sin cargarlo entero.
class RawLogReader {
public:
    RawLogReader();
    ~RawLogReader();
    RawLogReader(const RawLogReader&) = delete;
    RawLogReader& operator=(const RawLogReader&) = delete;

    bool open(const QString& path, QString* error = nullptr);
    bool next(RawLine& line);   // false al final; las filas mal formadas se cuentan y se saltan
    int malformed() const { return m_malformed; }

private:
    QFile* m_file = nullptr;
    int m_malformed = 0;
};

// Resultado de reprocesar, convertir o exportar: éxito, error, avisos y recuentos.
struct Result {
    bool ok = false;
    QString error;
    QStringList warnings;
    QString output;        // carpeta de la sesión o archivo creados
    QString sessionId;     // de la sesión creada
    qint64 rawLines = 0;
    qint64 samples = 0;
    qint64 skipped = 0;    // filas ilegibles de la entrada
};

QJsonObject readManifest(const QString& sessionDir);
// Reglas guardadas en el manifiesto. Sin manifiesto (sesiones de las Etapas 1 y
// 2) o con reglas que no se entienden, las de config/defaults.json, con aviso.
QualityRules manifestRules(const QJsonObject& manifest, QStringList* warnings);

// Reproceso determinista: raw.log -> parser -> reglas -> nueva sesión en
// `outDir` (raw.log idéntico y samples.csv recalculado). Con las mismas reglas,
// samples.csv sale idéntico al de la sesión original. Las líneas "ignored"
// (recepción desactivada) y "overlong" se copian sin procesar, como en vivo.
Result reprocess(const QString& sessionDir, const QualityRules& rules, const QString& outDir);

// Conversión de un CSV de cualquier formato legible (los anteriores a la Etapa 1
// y samples-v1) a una sesión v1 en `outDir`: manifest.json y samples.csv con las
// marcas de calidad recalculadas con `rules`. Los valores no cambian. No hay
// raw.log: el formato anterior no guardaba las líneas recibidas.
Result convertLegacy(const QString& csvPath, const QualityRules& rules, const QString& outDir);

// Exportación de una sesión (carpeta) o de un CSV legible al formato de 17
// columnas anterior a la Etapa 1 (encabezado de raw_telemetry.csv), con
// precisión completa. Sin dato -> vacío; un valor inválido -> vacío, salvo con
// keepInvalid (entonces se escribe el valor recibido).
Result exportLegacy17(const QString& input, const QString& outFile, bool keepInvalid);

// Sesiones que no se cerraron ordenadamente (manifest.json con state "open":
// cierre forzado, corte de luz) y que todavía no tienen su copia recuperada.
// `exclude` es la sesión en curso, que también está abierta. TC-DIST-08.
QStringList unclosedSessions(const QString& sessionsDir, const QString& exclude = QString());
// Carpeta de la copia recuperada de una sesión: <sesión>_recuperada.
QString recoveredDir(const QString& sessionDir);
// Recupera una sesión interrumpida sin tocarla (ADR-0004): reprocesa su raw.log
// con las reglas de su manifiesto en recoveredDir(), que queda cerrada y con los
// recuentos completos. Una última línea cortada se reprocesa como en vivo
// (incomplete o parse_error) si conserva sus cinco columnas; si no, se omite y
// queda un aviso («filas mal formadas de raw.log omitidas»).
Result recover(const QString& sessionDir);

QString fileSha256(const QString& path);

} // namespace SessionTools

#endif // SESSIONTOOLS_H
