#include "PreflightChecks.h"

using Theme::Level;

QVector<PreflightChecks::Item> PreflightChecks::run(const Inputs& in)
{
    QVector<Item> out;
    if (in.replay) {
        out.push_back({tr("Datos en vivo"), Level::Crit, tr("Se está reproduciendo un archivo")});
        return out;
    }
    out.push_back({tr("Puerto serie"), in.linkOpen ? Level::Ok : Level::Crit, in.linkOpen ? tr("Abierto") : tr("Sin abrir")});

    const bool fresh = in.sampleAgeS >= 0 && in.sampleAgeS < 2.0;
    out.push_back({tr("Telemetría"), fresh ? Level::Ok : Level::Crit,
                   in.sampleAgeS < 0 ? tr("No ha llegado ninguna trama")
                   : fresh           ? tr("%1 Hz").arg(in.rateHz, 0, 'f', 0)
                                     : tr("Sin datos desde hace %1 s").arg(in.sampleAgeS, 0, 'f', 0)});

    out.push_back({tr("GPS"),
                   in.satellites < in.minSatellites ? Level::Crit
                   : in.satellites < in.minSatellites + 2 || in.hdop < 0 || in.hdop > 2.0 ? Level::Warn : Level::Ok,
                   in.satellites < 0 ? tr("Sin dato")
                                     : tr("%1 satélites, HDOP %2").arg(in.satellites)
                                           .arg(in.hdop < 0 ? QStringLiteral("—") : QLocale().toString(in.hdop, 'f', 1))});

    out.push_back({tr("Altura"), in.heightKnown && in.onPad ? Level::Ok : Level::Crit,
                   !in.heightKnown ? tr("Sin dato: no se detectará el despegue")
                   : in.onPad      ? tr("Referencia de la rampa fijada")
                                   : tr("El vuelo anterior sigue abierto: pulse Reiniciar")});

    out.push_back({tr("Guardado"),
                   !in.storageOk || (in.freeDiskGb >= 0 && in.freeDiskGb < in.minDiskGb) ? Level::Crit : Level::Ok,
                   !in.storageOk       ? tr("No se puede escribir la sesión")
                   : in.freeDiskGb < 0 ? tr("Sesión abierta")
                                       : tr("%L1 GB libres").arg(in.freeDiskGb, 0, 'f', 1)});

    out.push_back({tr("Grabación (REC)"), in.recording ? Level::Ok : Level::Warn,
                   in.recording ? tr("En marcha") : tr("Apagada; la sesión se guarda igual")});

    if (in.cameras > 0)
        out.push_back({tr("Cámaras"), in.camerasConnected == in.cameras ? Level::Ok : Level::Warn,
                       tr("%1 de %2 con señal").arg(in.camerasConnected).arg(in.cameras)});
    if (in.batteryV >= 0)
        out.push_back({tr("Batería"), in.minBatteryV > 0 && in.batteryV < in.minBatteryV ? Level::Crit : Level::Ok,
                       tr("%L1 V").arg(in.batteryV, 0, 'f', 2)});
    if (in.packetLossPercent >= 0)
        out.push_back({tr("Enlace de radio"), in.packetLossPercent > 5 ? Level::Warn : Level::Ok,
                       tr("%L1 % de tramas perdidas").arg(in.packetLossPercent, 0, 'f', 1)});
    return out;
}

bool PreflightChecks::ready(const QVector<Item>& items)
{
    for (const Item& i : items)
        if (i.level == Level::Crit)
            return false;
    return !items.isEmpty();
}
