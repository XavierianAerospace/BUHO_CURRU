#include "DashboardViewModel.h"
#include "SensorManager.h"

#include <QCoreApplication>
#include <QtGlobal>

#include <algorithm>
#include <cmath>

const QVector<ChartSpec>& DashboardViewModel::charts()
{
    static const QVector<ChartSpec> specs = {
        // UI-05 (Etapa 4): HDOP es adimensional (antes «°») y los satélites son un
        // recuento (antes «Conexiones», con 3 decimales).
        {SensorField::Roll,        "Roll",        QCoreApplication::translate("DashboardViewModel", "Ángulo"),      "°",   0, 0, ChartFamily::Attitude,    2},
        {SensorField::Pitch,       "Pitch",       QCoreApplication::translate("DashboardViewModel", "Ángulo"),      "°",   0, 1, ChartFamily::Attitude,    2},
        {SensorField::Yaw,         "Yaw",         QCoreApplication::translate("DashboardViewModel", "Ángulo"),      "°",   0, 2, ChartFamily::Attitude,    2},
        {SensorField::Satellites,  QCoreApplication::translate("DashboardViewModel", "Satélites"),   QCoreApplication::translate("DashboardViewModel", "Satélites"),   "",    0, 3, ChartFamily::Gnss,        0},
        {SensorField::Latitude,    QCoreApplication::translate("DashboardViewModel", "Latitud"),     QCoreApplication::translate("DashboardViewModel", "Grados"),      "°",   1, 0, ChartFamily::Gnss,        6},
        {SensorField::Longitude,   QCoreApplication::translate("DashboardViewModel", "Longitud"),    QCoreApplication::translate("DashboardViewModel", "Grados"),      "°",   1, 1, ChartFamily::Gnss,        6},
        {SensorField::AltDiff,     "AltDiff",     QCoreApplication::translate("DashboardViewModel", "Metros"),      "m",   1, 2, ChartFamily::Environment, 2},
        {SensorField::Hdop,        "HDOP",        QCoreApplication::translate("DashboardViewModel", "Dilución"),    "",    1, 3, ChartFamily::Gnss,        2},
        {SensorField::Pressure,    QCoreApplication::translate("DashboardViewModel", "Presión"),     QCoreApplication::translate("DashboardViewModel", "Presión"),     "hPa", 2, 0, ChartFamily::Environment, 2},
        {SensorField::Temperature, QCoreApplication::translate("DashboardViewModel", "Temperatura"), QCoreApplication::translate("DashboardViewModel", "Temperatura"), "°C",  2, 1, ChartFamily::Environment, 2},
    };
    return specs;
}

DashboardViewModel::SampleUpdate DashboardViewModel::onSample(const SensorData& d)
{
    // DAT-13: segundos reales, no número de muestra.
    const double t = m_timeline.secondsFor(d);
    SampleUpdate update;
    const QVector<ChartSpec>& specs = charts();
    for (int i = 0; i < specs.size(); ++i) {
        // numeric() devuelve NaN si el dato falta o es inválido: no se grafica en
        // lugar de dibujar un valor inventado.
        const double value = d.numeric(specs[i].field);
        if (std::isnan(value) || std::isinf(value))
            continue;
        // Reglas por campo de la trama, no por el rótulo de la UI (ARQ-06).
        update.charts.push_back({i, t, value, valueText(specs[i], value),
                                 int(PhaseAlerts::check(m_checker, specs[i].field, value, m_flight))});
    }
    for (SensorField servo : {SensorField::Servo1, SensorField::Servo2, SensorField::Servo3, SensorField::Servo4})
        update.servos << servoText(d.numeric(servo));
    update.gpsDate = d.date.empty() ? QStringLiteral("—") : QString::fromStdString(d.date);
    update.packet = QCoreApplication::translate("DashboardViewModel", "Paquete: ") + d.serialize();
    return update;
}

QString DashboardViewModel::emptyText(const ChartSpec& spec)
{
    return QStringLiteral("%1: — %2").arg(spec.name, spec.unit).trimmed();
}

QString DashboardViewModel::valueText(const ChartSpec& spec, double value)
{
    return QStringLiteral("%1: %2 %3").arg(spec.name).arg(value, 0, 'f', spec.decimals).arg(spec.unit).trimmed();
}

QString DashboardViewModel::hoverText(const ChartSpec& spec, double t, double value)
{
    return QStringLiteral("t: %1 s\nv: %2 %3").arg(t, 0, 'f', 2).arg(value, 0, 'f', spec.decimals).arg(spec.unit).trimmed();
}

QString DashboardViewModel::axisTitle(const ChartSpec& spec)
{
    return spec.unit.isEmpty() ? spec.yTitle : QStringLiteral("%1 (%2)").arg(spec.yTitle, spec.unit);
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
    return seconds == 0 ? QCoreApplication::translate("DashboardViewModel", "Ventana: Máx") : QCoreApplication::translate("DashboardViewModel", "Ventana: %1 s").arg(seconds);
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
        return QCoreApplication::translate("DashboardViewModel", "Archivo");
    return framesLastSecond > 0 ? QStringLiteral("%1 Hz").arg(framesLastSecond) : QCoreApplication::translate("DashboardViewModel", "Sin datos");
}

QString DashboardViewModel::linkText(int linkState, const QString& port)
{
    switch (linkState) {
    case SensorManager::Open:         return QStringLiteral(" ") + port;
    case SensorManager::Opening:      return QCoreApplication::translate("DashboardViewModel", " %1 (abriendo)").arg(port);
    case SensorManager::Reconnecting: return QCoreApplication::translate("DashboardViewModel", " %1 (reconectando)").arg(port);
    default:                          return QCoreApplication::translate("DashboardViewModel", " %1 (cerrado)").arg(port);
    }
}

QString DashboardViewModel::reconfiguredText(const QString& port, bool opened)
{
    return QStringLiteral(" %1%2").arg(port, opened ? QString() : QCoreApplication::translate("DashboardViewModel", " (error)"));
}
