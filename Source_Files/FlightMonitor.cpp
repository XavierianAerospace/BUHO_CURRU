#include "FlightMonitor.h"

#include "core/config/AppConfig.h"

#include <QLocale>
#include <QMetaEnum>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kPublishMs = 500;

QJsonValue number(double v, int decimals)
{
    if (!std::isfinite(v))
        return QJsonValue(QJsonValue::Null);
    const double k = std::pow(10.0, decimals);
    return std::round(v * k) / k;
}

QJsonValue position(bool known, const GeoMath::Point& p)
{
    return known ? QJsonValue(QJsonObject{{"lat", number(p.latitude, 7)}, {"lon", number(p.longitude, 7)}})
                 : QJsonValue(QJsonValue::Null);
}

const char* alarmId(FlightMonitor::Alarm alarm)
{
    switch (alarm) {
    case FlightMonitor::Alarm::SignalLost: return "signal_lost";
    case FlightMonitor::Alarm::SignalBack: return "signal_back";
    case FlightMonitor::Alarm::FastDescent: return "fast_descent";
    case FlightMonitor::Alarm::Tilt: return "tilt";
    case FlightMonitor::Alarm::LowBattery: return "low_battery";
    case FlightMonitor::Alarm::DeployFailure: return "deploy_failure";
    }
    return "";
}

// Una condición sostenida (3 muestras) se avisa una vez y se rearma al desaparecer.
bool sustained(bool condition, int& run, bool& raised)
{
    if (!condition) {
        run = 0;
        raised = false;
        return false;
    }
    if (raised || ++run < 3)
        return false;
    raised = true;
    return true;
}

} // namespace

FlightMonitor::FlightMonitor(NotificationCenter* notifications, QObject* parent)
    : QObject(parent), m_notifications(notifications)
{
    m_watch = new QTimer(this);
    m_watch->setInterval(500);
    connect(m_watch, &QTimer::timeout, this, &FlightMonitor::checkSignal);
    m_watch->start();
}

void FlightMonitor::configure(const AppConfig& config)
{
    FlightRules rules = m_tracker.rules();
    rules.liftoffHeightM = config.flight("liftoffHeightM");
    rules.apogeeDropM = config.flight("apogeeDropM");
    m_tracker.setRules(rules);
    m_maxTilt = config.flight("maxTiltDeg");
    m_maxDescent = config.flight("maxDescentMps");
    m_minBattery = config.flight("minBatteryV");
    m_signalLostS = config.flight("signalLostS");
    m_landing.descentRateMps = config.flight("descentRateMps");
    m_landing.windSpeedMps = config.flight("windSpeedMps");
    m_landing.windFromDeg = config.flight("windFromDeg");
    m_landing.expectedApogeeM = config.flight("expectedApogeeM");
    emit updated();
}

void FlightMonitor::setLandingInputs(const LandingInputs& inputs)
{
    m_landing = inputs;
    publish(true);
    emit updated();
}

double FlightMonitor::sampleAgeS() const
{
    return m_hasSample && !m_last.replayed && m_sinceSample.isValid() ? double(m_sinceSample.elapsed()) / 1000.0 : -1.0;
}

void FlightMonitor::reset()
{
    m_tracker.reset();
    m_last = SensorData();
    m_hasSample = false;
    m_packets = PacketCounter();
    m_sinceSample.invalidate();
    m_signalLost = m_fastRaised = m_tiltRaised = m_batteryRaised = false;
    m_fastRun = m_tiltRun = m_batteryRun = 0;
    m_lastDeploy = LinkData::DeployUnknown;
    publish(true);
    emit updated();
}

bool FlightMonitor::setPadHere()
{
    if (!m_tracker.setPadHere())
        return false;
    publish(true);
    emit updated();
    return true;
}

PhaseAlerts::Context FlightMonitor::alertContext() const
{
    return {state().phase, m_hasSample ? tilt(m_last) : FlightState::kNaN, state().height, m_maxTilt};
}

// Cerca del apogeo el cohete, ya lento, se vuelca solo: no es una anomalía. La
// inclinación se vigila mientras suba a más de un cuarto de su velocidad máxima.
double FlightMonitor::tilt(const SensorData& sample) const
{
    const FlightState& s = state();
    if (s.phase == FlightPhase::Ascent && !(s.verticalSpeed > 0.25 * s.maxVerticalSpeed))
        return FlightState::kNaN;
    return m_tracker.tiltDeg(sample);
}

void FlightMonitor::onSample(const SensorData& sample)
{
    m_last = sample;
    m_hasSample = true;
    if (m_signalLost && !sample.replayed) {
        m_signalLost = false;
        raise(Alarm::SignalBack, tr("Señal recuperada"), QString(), Theme::Level::Ok);
    }
    m_sinceSample.start();
    m_packets.add(sample.link.packet, double(sample.rxMonoNs) / 1e9);
    const std::vector<FlightEvent> confirmed = m_tracker.update(sample);
    for (const FlightEvent& e : confirmed) {
        if (!sample.replayed)
            announceEvent(e);
        emit eventConfirmed(e);
    }
    if (!sample.replayed)
        checkSampleAlarms(sample);
    publish(!confirmed.empty());
    emit updated();
}

void FlightMonitor::announceEvent(const FlightEvent& e)
{
    QString text = eventName(e.type);
    static const char* const ids[] = {"liftoff", "apogee", "landing"};
    if (e.withdrawn)
        text = e.type == FlightEvent::Type::Apogee ? tr("Apogeo descartado: el cohete sigue subiendo")
                                                   : tr("Aterrizaje descartado: el cohete sigue bajando");
    else if (e.type == FlightEvent::Type::Apogee)
        text = tr("Apogeo: %1").arg(metres(e.height));
    else if (e.type == FlightEvent::Type::Landing && state().positionKnown && state().padKnown)
        text = tr("Aterrizaje a %1 de la rampa, rumbo %2").arg(metres(state().distance), compassName(state().bearing));
    m_notifications->post(e.withdrawn ? Theme::Level::Warn : Theme::Level::Ok, tr("Vuelo"), text);
    if (m_log)
        m_log(QStringLiteral("flight_phase"),
              QJsonObject{{"phase", ids[int(e.type)]}, {"withdrawn", e.withdrawn}, {"uncertainty_s", number(e.uncertaintyS, 1)}, {"t_plus_s", number(e.tPlusS, 2)}, {"height_m", number(e.height, 1)},
                          {"lat", e.positionKnown ? number(e.position.latitude, 7) : QJsonValue(QJsonValue::Null)},
                          {"lon", e.positionKnown ? number(e.position.longitude, 7) : QJsonValue(QJsonValue::Null)}});
    if (m_announce)
        m_announce(text, Tone::Info);
}

void FlightMonitor::raise(Alarm alarm, const QString& detail, const QString& action, Theme::Level level)
{
    m_notifications->post(level, tr("Vuelo"), detail, action);
    if (m_log)
        m_log(QStringLiteral("flight_alarm"), QJsonObject{{"alarm", alarmId(alarm)}, {"detail", detail}});
    if (m_announce)
        m_announce(detail, level == Theme::Level::Ok ? Tone::Info : Tone::Warning);
}

void FlightMonitor::checkSampleAlarms(const SensorData& sample)
{
    const FlightState& s = state();
    if (sustained(m_maxDescent > 0 && s.phase == FlightPhase::Descent && s.verticalSpeed < -m_maxDescent, m_fastRun, m_fastRaised))
        raise(Alarm::FastDescent, tr("Descenso muy rápido: %1 m/s").arg(-s.verticalSpeed, 0, 'f', 0),
              tr("Puede que el paracaídas no se haya abierto; despeje la zona"), Theme::Level::Crit);
    const double angle = tilt(sample);
    if (sustained(m_maxTilt > 0 && s.phase == FlightPhase::Ascent && angle > m_maxTilt, m_tiltRun, m_tiltRaised))
        raise(Alarm::Tilt, tr("Inclinación de %1° respecto a la rampa").arg(angle, 0, 'f', 0), QString(), Theme::Level::Warn);
    if (sustained(m_minBattery > 0 && sample.link.batteryV < m_minBattery, m_batteryRun, m_batteryRaised))
        raise(Alarm::LowBattery, tr("Batería baja: %L1 V").arg(double(sample.link.batteryV), 0, 'f', 2), QString(), Theme::Level::Warn);
    if (sample.link.deploy == LinkData::Failure && m_lastDeploy != LinkData::Failure)
        raise(Alarm::DeployFailure, tr("La aviónica informa de un fallo de recuperación"), tr("Despeje la zona"), Theme::Level::Crit);
    if (sample.link.deploy >= 0)
        m_lastDeploy = sample.link.deploy;
}

// En vuelo no se puede esperar a los 30 s del aviso general de señal.
void FlightMonitor::checkSignal()
{
    const double age = sampleAgeS();
    if (m_signalLost || !state().inFlight() || age < m_signalLostS)
        return;
    m_signalLost = true;
    raise(Alarm::SignalLost, tr("Señal perdida en vuelo"), tr("Apunte la antena hacia la última posición conocida"),
          Theme::Level::Crit);
    emit updated();
}

QJsonObject FlightMonitor::toJson() const
{
    static const char* const phases[] = {"unknown", "pad", "ascent", "descent", "landed"};
    static const char* const bases[] = {"", "configured", "ballistic", "measured"};
    const FlightState& s = state();
    const LandingEstimate l = landing();
    return QJsonObject{
        {"phase", phases[int(s.phase)]},
        {"t_plus_s", number(s.tPlusS, 1)},
        {"height_m", number(s.height, 1)},
        {"max_height_m", number(s.maxHeight, 1)},
        {"vertical_speed_mps", number(s.verticalSpeed, 1)},
        {"distance_m", number(s.distance, 0)},
        {"bearing_deg", number(s.bearing, 0)},
        {"pad", position(s.padKnown, s.pad)},
        {"last_position", position(s.positionKnown, s.position)},
        {"landing", l.valid() ? QJsonValue(QJsonObject{{"lat", number(l.point.latitude, 7)}, {"lon", number(l.point.longitude, 7)},
                                                       {"radius_m", number(l.radiusM, 0)}, {"eta_s", number(l.secondsToLanding, 0)},
                                                       {"basis", bases[int(l.basis)]}})
                              : QJsonValue(QJsonValue::Null)}};
}

void FlightMonitor::publish(bool now)
{
    if (!m_publish || (!now && m_sincePublish.isValid() && m_sincePublish.elapsed() < kPublishMs))
        return;
    m_sincePublish.start();
    m_publish(toJson());
}

QString FlightMonitor::phaseName(FlightPhase phase)
{
    switch (phase) {
    case FlightPhase::Pad: return tr("En la rampa");
    case FlightPhase::Ascent: return tr("Ascenso");
    case FlightPhase::Descent: return tr("Descenso");
    case FlightPhase::Landed: return tr("En tierra");
    case FlightPhase::Unknown: break;
    }
    return tr("Sin datos de vuelo");
}

QString FlightMonitor::eventName(FlightEvent::Type type)
{
    switch (type) {
    case FlightEvent::Type::Liftoff: return tr("Despegue");
    case FlightEvent::Type::Apogee: return tr("Apogeo");
    case FlightEvent::Type::Landing: break;
    }
    return tr("Aterrizaje");
}

QString FlightMonitor::deployName(int deploy)
{
    switch (deploy) {
    case LinkData::Safe: return tr("Seguro");
    case LinkData::Armed: return tr("Armado");
    case LinkData::Drogue: return tr("Piloto fuera");
    case LinkData::Main: return tr("Principal fuera");
    case LinkData::Failure: return tr("Fallo");
    default: return QStringLiteral("—");
    }
}

QString FlightMonitor::compassName(double bearing)
{
    if (!std::isfinite(bearing))
        return QStringLiteral("—");
    const QString names[] = {tr("norte"), tr("noreste"), tr("este"), tr("sureste"),
                             tr("sur"), tr("suroeste"), tr("oeste"), tr("noroeste")};
    return names[GeoMath::compassIndex(bearing)];
}

QString FlightMonitor::missionTime(const FlightState& s)
{
    return (s.liftoffUncertaintyS > 0 ? QStringLiteral("≈ ") : QString()) + missionTime(s.tPlusS);
}

QString FlightMonitor::missionTime(double t)
{
    if (!std::isfinite(t))
        return QStringLiteral("T+ —");
    const qint64 s = qint64(std::max(0.0, t));
    return QStringLiteral("T+ %1:%2:%3").arg(s / 3600, 2, 10, QChar('0')).arg(s / 60 % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
}

QString FlightMonitor::metres(double value, int decimals)
{
    if (!std::isfinite(value))
        return QStringLiteral("—");
    if (std::fabs(value) >= 10000)
        return QLocale().toString(value / 1000.0, 'f', 1) + QStringLiteral(" km");
    // Sin «-0 m» por el ruido en tierra.
    const double k = std::pow(10.0, decimals);
    const double rounded = std::round(value * k) / k + 0.0;
    return QLocale().toString(rounded == 0 ? 0.0 : rounded, 'f', decimals) + QStringLiteral(" m");
}
