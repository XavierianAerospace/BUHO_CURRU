// Utilidades compartidas por las pruebas de caracterización.
#pragma once

#include "DataCleaner.h"
#include "SensorData.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <vector>

namespace buho_test {

// Muestra válida de referencia. La fecha/hora GPS es deliberadamente distinta
// de la fecha del PC para poder distinguir cuál de las dos se persiste.
inline SensorData sample(int i = 0)
{
    SensorData d{};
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
    return d;
}

// Misma secuencia de llamada que SensorManager::processRawData (pasos 2-3).
inline SensorData cleanOne(DataCleaner& cleaner, const SensorData& in)
{
    std::vector<SensorData> v = {in};
    cleaner.clean(v);
    return v.back();
}

// El código de producción escribe en "../data" y "../Source_Py" relativos al
// directorio de trabajo. Cada prueba trabaja en <tmp>/work y restaura el
// directorio anterior al terminar.
class Workspace
{
public:
    Workspace() : m_previous(QDir::currentPath())
    {
        m_ok = m_tmp.isValid() && QDir(m_tmp.path()).mkpath("work")
               && QDir::setCurrent(m_tmp.path() + "/work");
    }
    ~Workspace() { QDir::setCurrent(m_previous); }
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

    bool isValid() const { return m_ok; }
    QString root() const { return m_tmp.path(); }
    QString work() const { return m_tmp.path() + "/work"; }
    QString path(const QString& relativeToRoot) const { return m_tmp.path() + "/" + relativeToRoot; }

private:
    QTemporaryDir m_tmp;
    QString m_previous;
    bool m_ok = false;
};

inline QByteArray readAll(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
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

inline QFileInfoList filesIn(const QString& dir, const QString& nameFilter)
{
    return QDir(dir).entryInfoList({nameFilter}, QDir::Files, QDir::Name);
}

} // namespace buho_test
