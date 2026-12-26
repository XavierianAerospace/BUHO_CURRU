#ifndef SESSIONWRITER_H
#define SESSIONWRITER_H

#include "core/quality/QualityRules.h"
#include "core/telemetry/SensorData.h"

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QString>

#include <fstream>
#include <string>
#include <vector>

// Escritura de una sesión o de una grabación (Etapa 1: DAT-02, DAT-03, DAT-07,
// DAT-09, DAT-11, REN-01, ARQ-04; Etapa 3: DAT-18).
//
// Los archivos se abren UNA vez y se escriben con un búfer de 64 KB (antes se
// abría, comprobaba y cerraba el archivo en cada muestra: ~8 ms). El llamador
// vacía el búfer periódicamente con flush() y cierra con close(), que también
// ejecuta el destructor.
//
//   sesión:    <datos>/sessions/<inicio UTC>/
//                 manifest.json   identificador, origen, reglas de calidad (y su
//                                 SHA-256), archivos y formatos, recuento; «state»
//                                 es "open" hasta el cierre ordenado
//                 raw.log         cada línea recibida, sin modificar
//                 samples.csv     esquema v1
//                 events.jsonl    conexión, recepción, reproducción, grabación...
//   grabación: <datos>/recordings/rec_<inicio UTC>.csv   (mismo formato que samples.csv;
//              los eventos de la sesión anotan su inicio y su fin)
//   errores:   <datos>/errores_sensores.csv              (acumulativo, como antes)
//
// Los esquemas publicados están en docs/04-Data/schemas.
class SessionWriter {
public:
    // Qué se escribe en manifest.json además de lo que el escritor sabe solo.
    struct Manifest {
        QString kind = QStringLiteral("live");   // live | converted | reprocessed
        QJsonObject source{{QStringLiteral("kind"), QStringLiteral("unknown")}};   // {"kind": "serial", "port": ..., "baud": ...}
        QString operatorName;                    // vacío: null
        QualityRules rules;
        bool withRawLog = true;                  // las sesiones convertidas no tienen raw.log
        bool withEvents = true;
    };

    SessionWriter() = default;
    ~SessionWriter();
    SessionWriter(const SessionWriter&) = delete;
    SessionWriter& operator=(const SessionWriter&) = delete;

    bool openSession(const QDateTime& startUtc, QString* error = nullptr);
    bool openSession(const QDateTime& startUtc, const Manifest& manifest, QString* error = nullptr);
    // Sesión en una carpeta concreta (conversor y reproceso). No debe existir o
    // debe estar vacía: nunca se sobrescribe una sesión.
    bool openSessionAt(const QString& directory, const QDateTime& startUtc, const Manifest& manifest,
                       QString* error = nullptr);
    bool openRecording(const QDateTime& startUtc, QString* error = nullptr);

    bool isOpen() const { return samples_.is_open(); }
    QString directory() const { return dir_; }        // vacío en grabaciones
    QString samplesPath() const { return samplesPath_; }
    QString rawLogPath() const { return rawPath_; }    // vacío en grabaciones
    QString sessionId() const { return sessionId_; }  // vacío en grabaciones

    void writeRaw(uint64_t seq, int64_t rxUtcMs, int64_t rxMonoNs, const char* status,
                  const QByteArray& line);
    void writeSample(const SensorData& d);
    void writeError(const SensorData& d, const std::string& detail);
    // Una línea de events.jsonl: {"seq", "t_utc", "t_mono_ns", "type", ...data}.
    void writeEvent(int64_t utcMs, int64_t monoNs, const QString& type, const QJsonObject& data = {});

    void flush();
    // Cierra los archivos y deja manifest.json en "closed" con la hora de cierre.
    void close();
    void close(const QDateTime& endUtc);

    // Nombre de la aplicación y commit con el que se configuró la compilación.
    static QJsonObject appInfo();

private:
    bool openStream(std::ofstream& stream, std::vector<char>& buffer, const QString& path,
                    bool append, QString* error);
    bool openFiles(const QString& directory, const QDateTime& startUtc, const Manifest& manifest,
                   QString* error);
    bool writeManifest(const QString& state, QString* error = nullptr);

    void writeSamplesHeader(bool withLink);
    void addLinkColumns();

    // El encabezado de samples.csv se escribe con la primera muestra: solo lleva las
    // columnas del enlace si la trama las trae.
    bool samplesHeaderPending_ = false;
    bool withLink_ = false;
    qint64 linkRetryAt_ = 0;   // muestra desde la que se vuelve a intentar addLinkColumns()

    std::ofstream raw_;
    std::ofstream samples_;
    std::ofstream errors_;
    std::ofstream events_;
    std::vector<char> rawBuf_;
    std::vector<char> samplesBuf_;
    std::vector<char> errorsBuf_;
    std::vector<char> eventsBuf_;
    QString dir_;
    QString samplesPath_;
    QString rawPath_;

    // manifest.json
    QString sessionId_;
    Manifest manifest_;
    QDateTime startUtc_;
    QDateTime endUtc_;   // solo durante close(endUtc)
    QMap<QString, qint64> rawStatus_;
    qint64 rawLines_ = 0;
    qint64 sampleCount_ = 0;
    qint64 eventCount_ = 0;
};

#endif // SESSIONWRITER_H
