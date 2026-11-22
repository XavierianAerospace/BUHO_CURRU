#include "DashboardViewModel.h"
#include "SensorManager.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>

const QVector<ChartSpec>& DashboardViewModel::charts()
{
    static const QVector<ChartSpec> specs = {
        {SensorField::Roll,        "Roll",        "Ángulo",      "°",          0, 0},
        {SensorField::Pitch,       "Pitch",       "Ángulo",      "°",          0, 1},
        {SensorField::Yaw,         "Yaw",         "Ángulo",      "°",          0, 2},
        {SensorField::Satellites,  "Satélites",   "Conexiones",  "Conexiones", 0, 3},
        {SensorField::Latitude,    "Latitud",     "Grados",      "°",          1, 0},
        {SensorField::Longitude,   "Longitud",    "Grados",      "°",          1, 1},
        {SensorField::AltDiff,     "AltDiff",     "Metros",      "m",          1, 2},
        {SensorField::Hdop,        "HDOP",        "Precisión",   "°",          1, 3},
        {SensorField::Pressure,    "Presión",     "Presión",     "hPa",        2, 0},
        {SensorField::Temperature, "Temperatura", "Temperatura", "°C",         2, 1},
    };
    return specs;
}

DashboardViewModel::SampleUpdate DashboardViewModel::onSample(const SensorData& d)
{
    if (m_restart) {
        m_index = 0;
        m_restart = false;
    }
    SampleUpdate update;
    const QVector<ChartSpec>& specs = charts();
    for (int i = 0; i < specs.size(); ++i) {
        // numeric() devuelve NaN si el dato falta o es inválido: no se grafica en
        // lugar de dibujar un valor inventado.
        const double value = d.numeric(specs[i].field);
        if (std::isnan(value) || std::isinf(value))
            continue;
        // Reglas por campo de la trama, no por el rótulo de la UI (ARQ-06).
        update.charts.push_back({i, double(m_index), value, valueText(specs[i], value),
                                 int(m_checker.check(specs[i].field, value))});
    }
    for (SensorField servo : {SensorField::Servo1, SensorField::Servo2, SensorField::Servo3, SensorField::Servo4})
        update.servos << servoText(d.numeric(servo));
    update.gpsDate = d.date.empty() ? QStringLiteral("—") : QString::fromStdString(d.date);
    update.packet = QStringLiteral("Paquete: ") + d.serialize();
    ++m_index;
    return update;
}

QString DashboardViewModel::emptyText(const ChartSpec& spec)
{
    return QStringLiteral("%1: — %2").arg(spec.name, spec.unit);
}

QString DashboardViewModel::valueText(const ChartSpec& spec, double value)
{
    return QStringLiteral("%1: %2 %3").arg(spec.name).arg(value, 0, 'f', 3).arg(spec.unit);
}

QString DashboardViewModel::hoverText(double t, double value, const QString& unit)
{
    return QStringLiteral("t: %1 s\nv: %2 %3").arg(t, 0, 'f', 2).arg(value, 0, 'f', 3).arg(unit);
}

QString DashboardViewModel::servoText(double value)
{
    return std::isfinite(value) ? QString::number(value) + QStringLiteral("°") : QStringLiteral("—");
}

int DashboardViewModel::windowSecondsAt(int sliderPosition)
{
    static const int seconds[8] = {5, 10, 20, 30, 40, 50, 60, 0};
    return seconds[qBound(0, sliderPosition, 7)];
}

QString DashboardViewModel::windowLabel(int seconds)
{
    return seconds == 0 ? QStringLiteral("Ventana: Máx") : QStringLiteral("Ventana: %1 s").arg(seconds);
}

std::pair<double, double> DashboardViewModel::xRange(double last, int windowSeconds)
{
    if (windowSeconds == 0)
        return {0.0, last};
    return {std::max(0.0, last - double(windowSeconds)), last};
}

std::pair<double, double> DashboardViewModel::yRangeWith(double min, double max, double value)
{
    if (min == max)
        return {value, value + 1};
    return {std::min(min, value), std::max(max, value)};
}

QString DashboardViewModel::rateText(int framesLastSecond, bool fileMode)
{
    if (fileMode)
        return QStringLiteral("Archivo");
    return framesLastSecond > 0 ? QStringLiteral("%1 Hz").arg(framesLastSecond) : QStringLiteral("Sin datos");
}

QString DashboardViewModel::linkText(int linkState, const QString& port)
{
    switch (linkState) {
    case SensorManager::Open:         return QStringLiteral(" ") + port;
    case SensorManager::Opening:      return QStringLiteral(" %1 (abriendo)").arg(port);
    case SensorManager::Reconnecting: return QStringLiteral(" %1 (reconectando)").arg(port);
    default:                          return QStringLiteral(" %1 (cerrado)").arg(port);
    }
}

QString DashboardViewModel::reconfiguredText(const QString& port, bool opened)
{
    return QStringLiteral(" %1%2").arg(port, opened ? QString() : QStringLiteral(" (error)"));
}
