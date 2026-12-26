#ifndef PREFLIGHTCHECKS_H
#define PREFLIGHTCHECKS_H

#include "Theme.h"

#include <QCoreApplication>
#include <QLocale>
#include <QString>
#include <QVector>

// Lista previa al lanzamiento: lo que la aplicación puede comprobar sola. Es una
// ayuda al operador, no un sistema de seguridad: la decisión de lanzar es del
// responsable del lanzamiento.
class PreflightChecks {
    Q_DECLARE_TR_FUNCTIONS(PreflightChecks)

public:
    struct Inputs {
        bool linkOpen = false;
        double sampleAgeS = -1;        // -1: sin datos
        double rateHz = 0;
        int satellites = -1;           // -1: sin dato
        int minSatellites = 4;
        double hdop = -1;
        bool heightKnown = false;
        bool onPad = false;
        bool recording = false;
        bool storageOk = true;
        double freeDiskGb = -1;
        double minDiskGb = 2;
        int camerasConnected = 0;
        int cameras = 0;               // 0: la vista de cámaras no está abierta
        double batteryV = -1;          // -1: la trama no la trae
        double minBatteryV = 0;
        double packetLossPercent = -1; // -1: la trama no lleva contador
        bool replay = false;
    };
    // Ok: listo. Warn: se puede lanzar, conviene mirarlo. Crit: falta algo.
    struct Item {
        QString name;
        Theme::Level level;
        QString detail;
    };

    static QVector<Item> run(const Inputs& in);
    static bool ready(const QVector<Item>& items);   // ninguno en Crit
};

#endif // PREFLIGHTCHECKS_H
