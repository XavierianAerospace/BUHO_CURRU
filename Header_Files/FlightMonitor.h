#ifndef FLIGHTMONITOR_H
#define FLIGHTMONITOR_H

#include "NotificationCenter.h"
#include "core/flight/FlightTracker.h"
#include "core/flight/LandingPredictor.h"
#include "core/flight/PhaseAlerts.h"
#include "core/telemetry/SensorData.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>

#include <functional>

class AppConfig;
class QTimer;

// Pérdida de tramas medida con el contador de la trama ampliada.
struct PacketStats {
    qint64 received = 0;
    qint64 lost = 0;
    int64_t last = -1;
    double lossPercent() const { return received + lost > 0 ? 100.0 * double(lost) / double(received + lost) : 0.0; }
};

// Modo vuelo (2026-12-25): sigue la fase del vuelo con las muestras de la línea de
// tiempo que se está viendo (en vivo o archivo), avisa al operador y publica el
// estado para el mapa. Lo crea WindowManager; las vistas lo leen.
//
// En vivo, cada fase y cada alarma va al centro de notificaciones, a events.jsonl
// de la sesión y a la voz. Al reproducir un archivo solo cambia la vista: un vuelo
// pasado no da alarmas.
class FlightMonitor : public QObject {
    Q_OBJECT

public:
    enum class Alarm { SignalLost, SignalBack, FastDescent, Tilt, LowBattery, DeployFailure };
    Q_ENUM(Alarm)
    enum class Tone { Info, Warning };

    explicit FlightMonitor(NotificationCenter* notifications, QObject* parent = nullptr);

    void configure(const AppConfig& config);

    void onSample(const SensorData& sample);
    void reset();

    const FlightState& state() const { return m_tracker.state(); }
    const std::vector<FlightEvent>& events() const { return m_tracker.events(); }
    const SensorData& lastSample() const { return m_last; }
    bool hasSample() const { return m_hasSample; }
    // Segundos desde la última muestra en vivo; -1 si no hay o es un archivo.
    double sampleAgeS() const;
    bool signalLost() const { return m_signalLost; }

    LandingInputs landingInputs() const { return m_landing; }
    void setLandingInputs(const LandingInputs& inputs);
    LandingEstimate landing() const { return LandingPredictor::predict(state(), m_landing); }

    PacketStats packets() const { return m_packets; }
    PhaseAlerts::Context alertContext() const;
    bool setPadHere();

    // Salidas, inyectables en las pruebas: voz, events.jsonl y publicación (TCP v1).
    void setAnnouncer(std::function<void(const QString& text, Tone tone)> f) { m_announce = std::move(f); }
    void setEventLogger(std::function<void(const QString& type, const QJsonObject& data)> f) { m_log = std::move(f); }
    void setPublisher(std::function<void(const QJsonObject& flight)> f) { m_publish = std::move(f); }

    static QString phaseName(FlightPhase phase);
    static QString eventName(FlightEvent::Type type);
    static QString deployName(int deploy);
    static QString compassName(double bearingDeg);
    // "T+ 00:01:23", "T− ..." no existe: sin despegue, "T+ —".
    static QString missionTime(double tPlusS);
    static QString metres(double value, int decimals = 0);   // "1 234 m", "12,3 km" o "—"
    QJsonObject toJson() const;

signals:
    void updated();
    void eventConfirmed(const FlightEvent& event);

private:
    double tilt(const SensorData& sample) const;
    void checkSignal();
    void checkSampleAlarms(const SensorData& sample);
    void raise(Alarm alarm, const QString& detail, const QString& action, Theme::Level level);
    void announceEvent(const FlightEvent& event);
    void publish(bool now);

    NotificationCenter* m_notifications = nullptr;
    FlightTracker m_tracker;
    LandingInputs m_landing;
    SensorData m_last;
    bool m_hasSample = false;
    PacketStats m_packets;
    QElapsedTimer m_sinceSample;
    QElapsedTimer m_sincePublish;
    QTimer* m_watch = nullptr;
    double m_maxTilt = 30.0;
    double m_maxDescent = 0.0;
    double m_minBattery = 0.0;
    double m_signalLostS = 3.0;
    bool m_signalLost = false;
    int m_fastRun = 0;
    int m_tiltRun = 0;
    int m_batteryRun = 0;
    bool m_fastRaised = false;
    bool m_tiltRaised = false;
    bool m_batteryRaised = false;
    int m_lastDeploy = LinkData::DeployUnknown;
    std::function<void(const QString&, Tone)> m_announce;
    std::function<void(const QString&, const QJsonObject&)> m_log;
    std::function<void(const QJsonObject&)> m_publish;
};

#endif // FLIGHTMONITOR_H
