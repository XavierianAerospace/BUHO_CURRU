#ifndef SESSIONWRITER_H
#define SESSIONWRITER_H

#include "core/telemetry/SensorData.h"

#include <QByteArray>
#include <QDateTime>
#include <QString>

#include <fstream>
#include <string>
#include <vector>

// Escritura de una sesión o de una grabación (Etapa 1: DAT-02, DAT-03, DAT-07,
// DAT-09, DAT-11, REN-01, ARQ-04).
//
// Los archivos se abren UNA vez y se escriben con un búfer de 64 KB (antes se
// abría, comprobaba y cerraba el archivo en cada muestra: ~8 ms). El llamador
// vacía el búfer periódicamente con flush() y cierra con close(), que también
// ejecuta el destructor.
//
//   sesión:    <datos>/sessions/<inicio UTC>/raw.log + samples.csv
//   grabación: <datos>/recordings/rec_<inicio UTC>.csv   (mismo formato que samples.csv)
//   errores:   <datos>/errores_sensores.csv              (acumulativo, como antes)
class SessionWriter {
public:
    SessionWriter() = default;
    ~SessionWriter();
    SessionWriter(const SessionWriter&) = delete;
    SessionWriter& operator=(const SessionWriter&) = delete;

    bool openSession(const QDateTime& startUtc, QString* error = nullptr);
    bool openRecording(const QDateTime& startUtc, QString* error = nullptr);

    bool isOpen() const { return samples_.is_open(); }
    QString directory() const { return dir_; }        // vacío en grabaciones
    QString samplesPath() const { return samplesPath_; }
    QString rawLogPath() const { return rawPath_; }    // vacío en grabaciones

    void writeRaw(uint64_t seq, int64_t rxUtcMs, int64_t rxMonoNs, const char* status,
                  const QByteArray& line);
    void writeSample(const SensorData& d);
    void writeError(const SensorData& d, const std::string& detail);

    void flush();
    void close();

private:
    bool openStream(std::ofstream& stream, std::vector<char>& buffer, const QString& path,
                    bool append, QString* error);

    std::ofstream raw_;
    std::ofstream samples_;
    std::ofstream errors_;
    std::vector<char> rawBuf_;
    std::vector<char> samplesBuf_;
    std::vector<char> errorsBuf_;
    QString dir_;
    QString samplesPath_;
    QString rawPath_;
};

#endif // SESSIONWRITER_H
