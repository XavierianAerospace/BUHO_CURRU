// Utilidades compartidas por las pruebas.
#pragma once

#include "core/quality/DataCleaner.h"
#include "core/telemetry/SensorData.h"
#include "core/bus/TelemetryBus.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <vector>

namespace buho_test {

// Registra cada muestra publicada en el bus y el texto que verían los clientes TCP.
class BusRecorder
{
public:
    // Las muestras se reciben en el hilo que crea el registrador (encoladas si el
    // bus emite desde el hilo de adquisición).
    explicit BusRecorder(TelemetryBus* bus)
    {
        m_connection = QObject::connect(bus, &TelemetryBus::samplePublished, &m_context, [this](const SensorData& s) {
            lines << s.serialize();
            samples.push_back(s);
        });
    }
    ~BusRecorder() { QObject::disconnect(m_connection); }
    BusRecorder(const BusRecorder&) = delete;
    BusRecorder& operator=(const BusRecorder&) = delete;

    QStringList lines;
    std::vector<SensorData> samples;

private:
    QObject m_context;
    QMetaObject::Connection m_connection;
};

// Muestra válida de referencia. La fecha/hora GPS es deliberadamente distinta
// de la fecha del PC para poder distinguir cuál de las dos se persiste.
inline SensorData sample(int i = 0)
{
    SensorData d;
    d.latitude = 4.62834567;
    d.longitude = -74.06412345;
    d.date = "2001-02-03";
    d.utc_time = "04:05:06.000";
    d.secs = float(i) * 0.2f;
    d.satellites = 9;
    d.hdop = 0.9f;
    d.Roll = 1.0f;
    d.Pitch = 1.0f;
    d.Yaw = 10.0f;
    d.Servo1 = d.Servo2 = d.Servo3 = d.Servo4 = 45.0f;
    d.AltDiff = 0.0f;
    d.pressure = 752.0f;     // Bogotá, ~2600 m
    d.temperature = 18.0f;
    d.seq = uint64_t(i + 1);
    d.rxUtcMs = 1795000000000 + int64_t(i) * 200;   // 2026-11-18T...Z, fijo
    d.rxMonoNs = int64_t(i) * 200000000;
    return d;
}

// Trama serie de 17 campos tal como la envía el firmware.
inline QByteArray frame17()
{
    return "4.62834567,-74.06412345,2001-02-03,04:05:06.000,1.00,9,0.90,1.50,-2.25,10.00,"
           "45.00,45.00,45.00,45.00,123.45,752.00,18.00";
}

inline QByteArray firstFields(const QByteArray& line, int n)
{
    return line.split(',').mid(0, n).join(',');
}

// Evalúa una muestra como lo hace SensorManager y la devuelve con sus banderas.
inline SensorData assessOne(DataCleaner& cleaner, SensorData d, std::string* detail = nullptr)
{
    const std::string err = cleaner.assess(d);
    if (detail)
        *detail = err;
    return d;
}

// Directorio temporal propio. Los datos de la aplicación van a <tmp>/data
// (BUHO_DATA_DIR) y la configuración del usuario a <tmp>/config.json
// (BUHO_CONFIG); el directorio de trabajo pasa a <tmp>/work para detectar
// cualquier escritura relativa residual. Se restaura todo al terminar.
class Workspace
{
public:
    Workspace()
        : m_previousCwd(QDir::currentPath()),
          m_previousDataDir(qgetenv("BUHO_DATA_DIR")),
          m_hadDataDir(qEnvironmentVariableIsSet("BUHO_DATA_DIR")),
          m_previousConfig(qgetenv("BUHO_CONFIG")),
          m_hadConfig(qEnvironmentVariableIsSet("BUHO_CONFIG"))
    {
        m_ok = m_tmp.isValid() && QDir(m_tmp.path()).mkpath("work")
               && QDir::setCurrent(m_tmp.path() + "/work");
        qputenv("BUHO_DATA_DIR", dataDir().toUtf8());
        qputenv("BUHO_CONFIG", configFile().toUtf8());
    }
    ~Workspace()
    {
        QDir::setCurrent(m_previousCwd);
        if (m_hadDataDir)
            qputenv("BUHO_DATA_DIR", m_previousDataDir);
        else
            qunsetenv("BUHO_DATA_DIR");
        if (m_hadConfig)
            qputenv("BUHO_CONFIG", m_previousConfig);
        else
            qunsetenv("BUHO_CONFIG");
    }
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

    bool isValid() const { return m_ok; }
    QString root() const { return m_tmp.path(); }
    QString work() const { return m_tmp.path() + "/work"; }
    QString dataDir() const { return m_tmp.path() + "/data"; }
    QString configFile() const { return m_tmp.path() + "/config.json"; }
    QString path(const QString& relativeToRoot) const { return m_tmp.path() + "/" + relativeToRoot; }

    // Carpetas de sesión creadas en <datos>/sessions.
    QFileInfoList sessions() const
    {
        return QDir(dataDir() + "/sessions").entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    }

private:
    QTemporaryDir m_tmp;
    QString m_previousCwd;
    QByteArray m_previousDataDir;
    bool m_hadDataDir = false;
    QByteArray m_previousConfig;
    bool m_hadConfig = false;
    bool m_ok = false;
};

inline QByteArray readAll(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

// Escribe `content` tal cual (crea la carpeta si hace falta).
inline bool writeFile(const QString& path, const QByteArray& content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(content) == content.size();
}

inline QJsonObject readJsonObject(const QString& path)
{
    return QJsonDocument::fromJson(readAll(path)).object();
}

// Líneas del archivo en UTF-8, sin la línea vacía final.
inline QStringList readLines(const QString& path)
{
    QString text = QString::fromUtf8(readAll(path));
    text.replace("\r\n", "\n");
    QStringList lines = text.split('\n');
    if (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();
    return lines;
}

// Cada línea de un archivo JSON Lines (events.jsonl).
inline QList<QJsonObject> readJsonLines(const QString& path)
{
    QList<QJsonObject> out;
    for (const QString& line : readLines(path))
        out << QJsonDocument::fromJson(line.toUtf8()).object();
    return out;
}

inline QFileInfoList filesIn(const QString& dir, const QString& nameFilter)
{
    return QDir(dir).entryInfoList({nameFilter}, QDir::Files, QDir::Name);
}

// Columna `name` de una fila de samples.csv, usando el encabezado.
inline QString column(const QStringList& csvLines, int row, const QString& name)
{
    const QStringList header = csvLines.value(0).split(',');
    const int c = header.indexOf(name);
    return c < 0 ? QString("<sin columna %1>").arg(name) : csvLines.value(row).split(',').value(c);
}

} // namespace buho_test
