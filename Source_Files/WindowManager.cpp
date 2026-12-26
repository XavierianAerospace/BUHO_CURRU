#include "WindowManager.h"
#include "widget.h"
#include "Graph3DWindow.h"
#include "MainShell.h"
#include "SerialConfigDialog.h"
#include "NotificationCenter.h"
#include "FlightMonitor.h"
#include "FlightView.h"
#include "MobileDialog.h"
#include "PublicView.h"
#include "VideoSubsystem.h"
#include "VoiceAnnouncer.h"
#include "core/bus/TelemetryBus.h"
#include "infrastructure/publish/MobileServer.h"
#include "infrastructure/storage/DataPaths.h"
#include "core/session/SessionClock.h"
#include <QCoreApplication>
#include <QApplication>
#include <QMessageBox>
#include <QJsonArray>
#include <QJsonObject>
#include <cmath>
#include <QDateTime>
#include <QFileInfo>
#include <QTimer>
#include <QDebug>

WindowManager::WindowManager(QObject* parent) : QObject(parent) {
    // Cronómetro de sesión (ARQ-02): antes vivía en la ventana 2D.
    m_clock = new SessionClock(this, 1000, m_config->signalTimeoutMs());
    m_notifications = new NotificationCenter(this);
    connect(m_clock, &SessionClock::elapsedChanged, this, [this](int seconds) {
        setSessionTimerText(SessionClock::format(seconds));
    });
    connect(m_clock, &SessionClock::signalLostChanged, this, [this](bool lost) {
        if (lost) {
            qWarning().noquote() << QString("No se han recibido datos en %1 s. Deteniendo el contador.")
                                        .arg(m_clock->signalTimeoutMs() / 1000);
            setSessionTimerText(QCoreApplication::translate("WindowManager", "Señal perdida. Cronómetro detenido."));
            m_notifications->post(Theme::Level::Warn, QCoreApplication::translate("WindowManager", "Telemetría"),
                                  QCoreApplication::translate("WindowManager", "Sin datos desde hace %1 s").arg(m_clock->signalTimeoutMs() / 1000),
                                  QCoreApplication::translate("WindowManager", "Compruebe la radio y el puerto serie"));
        }
    });

    m_flight = new FlightMonitor(m_notifications, this);
    m_voice = new VoiceAnnouncer(this);
    m_flight->setAnnouncer([this](const QString& text, FlightMonitor::Tone tone) { m_voice->announce(text, tone); });
    m_flight->setEventLogger([this](const QString& type, const QJsonObject& data) {
        if (m_sensorManager)
            m_sensorManager->logEvent(type, data);
    });
    connect(this, &WindowManager::dataResetRequested, m_flight, &FlightMonitor::reset);

    // Video grabado sincronizado con la reproducción: se revisa dos veces por segundo.
    m_videoSync = new QTimer(this);
    m_videoSync->setInterval(500);
    connect(m_videoSync, &QTimer::timeout, this, [this] {
        if (m_video && m_modoArchivo && m_replayUtcMs > 0)
            m_video->syncPlayback(m_replayUtcMs, m_replaySpeed, m_replayPaused || m_replayDone);
    });

    m_timerGrabacion = new QTimer(this);

    connect(m_timerGrabacion, &QTimer::timeout, this, [this]() {
        m_tiempoGrabacion = m_tiempoGrabacion.addSecs(1);
        m_recordingWriter.flush();   // como máximo 1 s sin escribir en disco
        emit recordingTimerUpdated(m_tiempoGrabacion.toString("hh:mm:ss"));
    });

    // Una grabación en curso se cierra completa al salir de la aplicación (DAT-03).
    if (QCoreApplication* app = QCoreApplication::instance())
        connect(app, &QCoreApplication::aboutToQuit, this, &WindowManager::detenerGrabacion);
}

// Un campo fuera del rango de las reglas se guarda, pero ni se grafica ni se
// publica: si pasa de forma sostenida hay que decirlo, o la vista parece
// averiada (visto en uso real: la misión orbital simulada con las reglas
// normales no dibujaba la órbita y nada lo explicaba).
void WindowManager::watchInvalidFields(const SensorData& sample) {
    struct Watched { SensorField field; const char* name; const char* unit; };
    static const Watched kWatched[] = {
        {SensorField::AltDiff, QT_TR_NOOP("Altura"), "m"},         {SensorField::Latitude, QT_TR_NOOP("Latitud"), "°"},
        {SensorField::Longitude, QT_TR_NOOP("Longitud"), "°"},     {SensorField::Pressure, QT_TR_NOOP("Presión"), "hPa"},
        {SensorField::Temperature, QT_TR_NOOP("Temperatura"), "°C"}, {SensorField::Hdop, "HDOP", ""},
        {SensorField::Roll, "Roll", "°"},              {SensorField::Pitch, "Pitch", "°"},
        {SensorField::Yaw, "Yaw", "°"}};
    constexpr int kSustained = 10;
    for (const Watched& w : kWatched) {
        int& run = m_invalidRun[static_cast<int>(w.field)];
        if (!sample.isInvalid(w.field)) {
            run = 0;
            continue;
        }
        if (++run != kSustained)
            continue;   // una vez por episodio
        QString action = tr("Se guarda en la sesión. Si el valor es correcto, amplíe su rango en la configuración (quality.fields)");
        if (w.field == SensorField::AltDiff)
            action += tr("; para la misión orbital simulada, abra la aplicación con --profile mision_orbital");
        m_notifications->post(Theme::Level::Warn, tr("Calidad de datos"),
                              tr("%1 fuera del rango admitido (%2 %3): no se dibuja ni se publica")
                                  .arg(tr(w.name))
                                  .arg(sample.stored(w.field), 0, 'f', 1)
                                  .arg(QString::fromUtf8(w.unit)).simplified().replace(" )", ")"),
                              action);
    }
}

WindowManager::~WindowManager() {
    m_recordingWriter.close();
}

void WindowManager::setConfig(AppConfig* config) {
    m_config = config ? config : &m_defaultConfig;
    m_clock->setSignalTimeoutMs(m_config->signalTimeoutMs());
    m_flight->configure(*m_config);
    m_voice->setEnabled(m_config->flightVoice());
}

void WindowManager::setSensorManager(SensorManager* manager) {
    m_sensorManager = manager;
    if (m_sensorManager) {
        // Primero el modo vuelo: las vistas leen su fase al recibir la misma muestra.
        connect(m_sensorManager->bus(), &TelemetryBus::samplePublished, m_flight, [this](const SensorData& sample) {
            if (sample.replayed != m_modoArchivo)
                return;
            if (sample.replayed)
                m_replayUtcMs = sample.rxUtcMs;
            m_flight->onSample(sample);
        }, Qt::QueuedConnection);
        m_flight->setPublisher([this](const QJsonObject& flight) { m_sensorManager->bus()->publishFlight(flight); });
        connect(m_sensorManager, &SensorManager::commandResult, this, [this](const QString& command, const QString& result) {
            const bool ok = result == QLatin1String("ok");
            const QString detail = ok ? tr("la aviónica confirmó la orden")
                                   : result == QLatin1String("rejected") ? tr("la aviónica rechazó la orden")
                                   : result == QLatin1String("busy") ? tr("no se envió: la orden anterior aún espera respuesta")
                                   : result == QLatin1String("timeout") ? tr("sin respuesta en 3 s")
                                                                        : tr("no se envió: el puerto no está abierto para escribir");
            m_notifications->post(ok ? Theme::Level::Ok : Theme::Level::Warn, tr("Aviónica"), QStringLiteral("%1: %2").arg(command, detail));
        });
        // La grabación toma las muestras directamente de la adquisición: ya no
        // depende de que la ventana 2D esté abierta (DAT-11).
        connect(m_sensorManager, &SensorManager::sampleProcessed,
                this, &WindowManager::procesarDatos);
        // El cronómetro avanza con las muestras en vivo (no con la reproducción).
        connect(m_sensorManager, &SensorManager::sampleProcessed,
                m_clock, [this](const SensorData&) { m_clock->onSample(); });
        connect(m_sensorManager, &SensorManager::sampleProcessed, this, &WindowManager::watchInvalidFields);
        // Estado de recepción real, también tras "Ver antiguos" (UI-04).
        connect(m_sensorManager, &SensorManager::receivingEnabledChanged,
                this, &WindowManager::receptionStatusChanged);
        // "Reiniciar" llega al cronómetro y a las vistas cuando la adquisición
        // terminó de cerrar la sesión y después de cualquier muestra que aún
        // estuviera en cola (que, si no, volvería a arrancar el cronómetro).
        connect(m_sensorManager, &SensorManager::sessionCleared, this, [this] {
            m_clock->reset();
            m_storageFailed = false;
            // La sesión nueva empieza su reloj en cero: en un mismo archivo el tiempo
            // volvería atrás y el vuelo no se podría analizar.
            if (m_recording) {
                detenerGrabacion();
                iniciarGrabacion();
                if (m_recording)   // si no se pudo, iniciarGrabacion() ya avisó
                    m_notifications->post(Theme::Level::Ok, tr("Grabación"), tr("Sesión reiniciada: la grabación sigue en un archivo nuevo"));
            }
            m_invalidRun.fill(0);
            emit dataResetRequested();
        });
        // UI-02: el estado del enlace y los fallos del almacenamiento llegan al
        // centro de notificaciones (antes solo a qWarning).
        connect(m_sensorManager, &SensorManager::linkStateChanged, this, [this](int state, const QString& detail) {
            const QString port = m_sensorManager->currentPort();
            if (state == SensorManager::Reconnecting)
                m_notifications->post(Theme::Level::Warn, tr("Puerto serie"),
                                      tr("%1 no responde; se reintenta solo").arg(port),
                                      detail.isEmpty() ? tr("Revise el cable USB o elija otro puerto")
                                                       : detail);
            else if (state == SensorManager::Open && m_lastLink == SensorManager::Reconnecting)
                m_notifications->post(Theme::Level::Ok, tr("Puerto serie"), tr("%1 abierto de nuevo").arg(port));
            m_lastLink = state;
        });
        connect(m_sensorManager, &SensorManager::storageError, this, [this](const QString& error) {
            m_storageFailed = true;
            m_notifications->post(Theme::Level::Crit, tr("Almacenamiento"),
                                  tr("No se pueden guardar los datos de la sesión: %1").arg(error),
                                  tr("Revise el espacio libre y la carpeta de datos (data.dir); la adquisición sigue"));
        });
        // Al abrir un archivo mientras se veía otro, sus últimas muestras aún estaban
        // en cola: se vacía de nuevo cuando ya pasaron todas.
        connect(m_sensorManager, &SensorManager::replayOpened, this, [this] {
            if (!m_modoArchivo)
                return;
            m_replayUtcMs = 0;
            m_replayDone = false;
            emit dataResetRequested();
        });
        connect(m_sensorManager, &SensorManager::replayFinished, this, [this](qint64) { m_replayDone = true; });
        connect(m_sensorManager, &SensorManager::replayProgress, this, &WindowManager::replayProgress);
        connect(m_sensorManager, &SensorManager::replayFinished, this, &WindowManager::replayFinished);
        connect(m_sensorManager, &SensorManager::replayFailed, this, [this](const QString& error) {
            m_notifications->post(Theme::Level::Warn, tr("Reproducción"), error,
                                  tr("Elija otra grabación o salga del modo archivo para volver a la recepción en vivo"));
        });
        m_sensorManager->setReplaySpeed(m_replaySpeed);
    }
}

void WindowManager::setShell(MainShell* shell) {
    m_shell = shell;
}

MainShell* WindowManager::shell() const {
    return m_shell;
}

void WindowManager::openView(View view) {
    if (m_shell) {
        m_shell->showView(view);
        m_shell->raise();
        m_shell->activateWindow();
        return;
    }
    QWidget* window = view == View::Dashboard2D ? static_cast<QWidget*>(widget())
                      : view == View::Graphs3D  ? static_cast<QWidget*>(graph3D())
                                                : static_cast<QWidget*>(flightView());
    if (!window) {
        if (!m_sensorManager)
            return;   // las vistas necesitan la adquisición en marcha
        if (view == View::Dashboard2D)
            window = new Widget(this);
        else if (view == View::Graphs3D)
            window = new Graph3DWindow(this);
        else
            registerFlightView(static_cast<FlightView*>(window = new FlightView(this)));
        window->resize(1280, 720);
    }
    window->show();
    window->raise();
    window->activateWindow();
}

FlightView* WindowManager::flightView() const {
    return m_flightView;
}

void WindowManager::registerFlightView(FlightView* view) {
    m_flightView = view;
    connect(view, &FlightView::publicViewRequested, this, [this, view] { openPublicView(view); });
    connect(view, &FlightView::mobileViewRequested, this, [this, view] { openMobileDialog(view); });
}

void WindowManager::openPublicView(QWidget* reference) {
    if (!m_publicView) {
        m_publicView = new PublicView(m_flight);
        m_publicView->setAttribute(Qt::WA_DeleteOnClose);
        m_publicView->setAttribute(Qt::WA_QuitOnClose, false);   // cerrar las demás ventanas termina la aplicación
    }
    m_publicView->showOnBestScreen(reference);
}

void WindowManager::openMobileDialog(QWidget* parent) {
    MobileDialog(this, parent).exec();
}

void WindowManager::setMobileServer(MobileServer* server) {
    m_mobile = server;
    if (!m_mobile)
        return;
    m_mobile->setStateProvider([this] { return mobileState(); });
    m_mobile->setTexts({{"lang", m_config->uiLanguage()},
                        {"open", tr("Abrir la última posición en el mapa")},
                        {"offline", tr("Sin conexión con la estación de tierra")}});
}

bool WindowManager::startMobileView(QString* error) {
    if (!m_mobile) {
        if (error) *error = tr("no disponible");
        return false;
    }
    return m_mobile->start(m_config->mobileBind(), m_config->mobilePort(), error);
}

void WindowManager::stopMobileView() {
    if (m_mobile)
        m_mobile->stop();
}

bool WindowManager::mobileRunning() const { return m_mobile && m_mobile->isRunning(); }

QStringList WindowManager::mobileUrls() const { return m_mobile ? m_mobile->urls() : QStringList(); }

QJsonObject WindowManager::mobileState() const {
    const FlightState& s = m_flight->state();
    const double age = m_flight->sampleAgeS();
    const auto card = [](const QString& name, const QString& value) { return QJsonArray{name, value}; };
    const auto speed = [](double v) { return std::isfinite(v) ? QStringLiteral("%1 m/s").arg(std::round(v) + 0.0, 0, 'f', 0) : QStringLiteral("—"); };
    const LandingEstimate l = m_flight->landing();
    QJsonArray cards{card(tr("Altura"), FlightMonitor::metres(s.height)), card(tr("Altura máxima"), FlightMonitor::metres(s.maxHeight)),
                     card(tr("Velocidad vertical"), speed(s.verticalSpeed)),
                     card(tr("Distancia a la rampa"), s.positionKnown ? FlightMonitor::metres(s.distance) : QStringLiteral("—")),
                     card(tr("Rumbo al cohete"), s.positionKnown && s.distance > 15
                              ? QStringLiteral("%1° %2").arg(s.bearing, 0, 'f', 0).arg(FlightMonitor::compassName(s.bearing)) : QStringLiteral("—")),
                     card(tr("Caída estimada"), l.valid() ? FlightMonitor::metres(l.distanceFromPad) : QStringLiteral("—"))};
    const bool ok = m_modoArchivo || (age >= 0 && age < 3);
    return QJsonObject{
        {"phase", FlightMonitor::phaseName(s.phase)},
        {"clock", FlightMonitor::missionTime(s)},
        {"link", m_modoArchivo ? tr("Reproducción de un archivo") : age < 0 ? tr("Sin telemetría")
                                                                              : tr("Última trama hace %1 s").arg(age, 0, 'f', 0)},
        {"linkOk", ok},
        {"cards", cards},
        {"position", s.positionKnown ? QJsonValue(QJsonObject{{"lat", QString::number(s.position.latitude, 'f', 6)},
                                                              {"lon", QString::number(s.position.longitude, 'f', 6)}})
                                     : QJsonValue(QJsonValue::Null)}};
}

QString WindowManager::currentSamplesPath() const {
    if (m_modoArchivo)
        return m_replayPath;
    const QString dir = m_sensorManager ? m_sensorManager->sessionDirectory() : QString();
    return dir.isEmpty() ? QString() : dir + QStringLiteral("/samples.csv");
}

void WindowManager::flushFiles() {
    if (m_sensorManager)
        m_sensorManager->flushFiles();
    m_recordingWriter.flush();
}

bool WindowManager::sendAvionicsCommand(QWidget* parent, const QString& command) {
    if (!m_sensorManager || !m_config->commandsEnabled())
        return false;
    const auto refusedInFlight = [&] {
        if (!m_flight->state().inFlight())
            return false;
        m_notifications->post(Theme::Level::Warn, tr("Aviónica"), tr("%1 no se envía con el cohete en vuelo").arg(command));
        return true;
    };
    if (refusedInFlight())
        return false;
    if (command != QLatin1String("PING")
        && !confirm(parent, tr("Orden a la aviónica"),
                    tr("Se enviará %1 a la aviónica. El cohete debe estar quieto y en su posición de referencia.\n¿Desea enviarla?").arg(command)))
        return false;
    // Pudo despegar con el diálogo abierto.
    if (refusedInFlight())
        return false;
    m_sensorManager->sendCommand(command);
    return true;
}

void WindowManager::registerWidget(Widget* w) {
    m_widget = w;
}

void WindowManager::registerGraph3D(Graph3DWindow* g) {
    m_graph3D = g;
}

Widget* WindowManager::widget() const {
    return m_widget;
}

Graph3DWindow* WindowManager::graph3D() const {
    return m_graph3D;
}

void WindowManager::iniciarGrabacion() {
    if (m_recording) return;

    QString error;
    if (!m_recordingWriter.openRecording(QDateTime::currentDateTimeUtc(), &error)) {
        qWarning() << "WindowManager: no se pudo iniciar la grabación:" << error;
        m_notifications->post(Theme::Level::Crit, tr("Grabación"), tr("No se está grabando: %1").arg(error),
                              tr("Revise el espacio libre y la carpeta de datos (data.dir); la sesión se guarda aparte"));
        return;
    }
    if (m_video && m_config->recordVideo())
        m_video->startRecording(m_recordingWriter.samplesPath());
    m_tiempoGrabacion = QTime(0, 0, 0);
    m_timerGrabacion->start(1000);
    m_recording = true;
    // DAT-18: la grabación queda anotada en los eventos de la sesión.
    if (m_sensorManager)
        m_sensorManager->logEvent("recording_started", {{"file", QFileInfo(m_recordingWriter.samplesPath()).fileName()}});

    emit recordingStatusChanged(true);
    emit recordingTimerUpdated("00:00:00");
}

void WindowManager::detenerGrabacion() {
    if (!m_recording) return;

    m_recordingWriter.close();
    if (m_video)
        m_video->stopRecording();
    m_timerGrabacion->stop();
    m_recording = false;
    if (m_sensorManager)
        m_sensorManager->logEvent("recording_stopped", {{"file", QFileInfo(m_recordingWriter.samplesPath()).fileName()}});

    emit recordingStatusChanged(false);
}

QString WindowManager::tiempoGrabacionTexto() const {
    return m_tiempoGrabacion.toString("hh:mm:ss");
}

void WindowManager::setReceivingEnabled(bool enabled) {
    if (m_sensorManager) {
        m_sensorManager->setReceivingEnabled(enabled);
        // Siempre se emite el estado real: el botón pulsado puede no coincidir.
        emit receptionStatusChanged(m_sensorManager->isReceivingEnabled());
    }
}

bool WindowManager::isReceivingEnabled() const {
    if (m_sensorManager) {
        return m_sensorManager->isReceivingEnabled();
    }
    return true;
}

void WindowManager::setSessionTimerText(const QString& text) {
    m_sessionTimer = text;
    emit sessionTimerUpdated(m_sessionTimer);
}

void WindowManager::requestReset() {
    if (m_sensorManager) {
        m_sensorManager->clearData();   // sessionCleared -> cronómetro a cero y dataResetRequested
    } else {
        m_clock->reset();
        emit dataResetRequested();
    }
}

void WindowManager::procesarDatos(const SensorData& data) {
    if (m_recording) {
        m_recordingWriter.writeSample(data);
    }
}

void WindowManager::setModoArchivo(bool enabled, const QString& fileName, const QString& path) {
    m_modoArchivo = enabled;
    m_replayPath = enabled ? path : QString();
    m_replayUtcMs = 0;
    if (enabled && m_video) {
        m_video->loadRecordedVideo(DataPaths::recordingsDir());
        m_videoSync->start();
    } else {
        m_videoSync->stop();
        if (m_video)
            m_video->stopPlayback();
    }
    m_archivoActual = fileName;
    if (!enabled && m_sensorManager) {
        // Al salir del modo archivo la recepción vuelve al estado anterior (UI-04).
        m_sensorManager->endReplay();
    }
    m_replayPaused = false;
    if (m_sensorManager)
        m_sensorManager->setReplayPaused(false);
    emit modoArchivoChanged(enabled, fileName);
    // El archivo empieza su propio eje de tiempo: las vistas se vacían antes de
    // que llegue su primera muestra (está en cola detrás de esta llamada).
    if (enabled)
        emit dataResetRequested();
}

bool WindowManager::confirm(QWidget* parent, const QString& title, const QString& text) const {
    if (m_confirmer)
        return m_confirmer(parent, title, text);
    return QMessageBox::question(parent, title, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
           == QMessageBox::Yes;
}

void WindowManager::setThemeMode(Theme::Mode mode, bool persist) {
    m_theme = mode;
    if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance()))
        Theme::apply(*app, mode);
    if (persist) {
        QString error;
        if (!m_config->saveUserValues(QJsonObject{{"ui.theme", Theme::modeName(mode)}}, &error))
            qWarning().noquote() << "No se pudo guardar el tema:" << error;
    }
    emit themeChanged(mode);
}

void WindowManager::setReplaySpeed(double factor) {
    m_replaySpeed = factor < 0 ? 0.0 : factor;
    if (m_sensorManager)
        m_sensorManager->setReplaySpeed(m_replaySpeed);
}

void WindowManager::setReplayPaused(bool paused) {
    m_replayPaused = paused;
    if (m_sensorManager)
        m_sensorManager->setReplayPaused(paused);
}

void WindowManager::abrirDialogoSerial(QWidget* parent) {
    // Antes solo funcionaba con la ventana 2D abierta (ARQ-02).
    const SerialConfigDialog::Result r =
        SerialConfigDialog::run(parent ? parent : QApplication::activeWindow(), m_sensorManager);
    if (!r.accepted)
        return;
    // COM-05: antes se volvía a COM3 en cada arranque. Se guarda aunque el puerto
    // no haya abierto: es la elección del usuario y la adquisición lo reintenta.
    QString error;
    if (!m_config->saveUserValues(QJsonObject{{"serial.port", r.port}, {"serial.baud", r.baud}}, &error))
        qWarning() << "WindowManager: no se pudo guardar el puerto serie en" << m_config->userFile() << ":" << error;
}

bool WindowManager::aplicarPuertoSerie(const QString& port, int baud) {
    if (!m_sensorManager || port.trimmed().isEmpty() || baud <= 0)
        return false;
    const bool opened = m_sensorManager->setSerial(port.trimmed(), baud);
    QString error;
    if (!m_config->saveUserValues(QJsonObject{{"serial.port", port.trimmed()}, {"serial.baud", baud}}, &error))
        m_notifications->post(Theme::Level::Warn, tr("Configuración"), tr("No se pudo guardar el puerto: ") + error);
    if (!opened)
        m_notifications->post(Theme::Level::Warn, tr("Puerto serie"),
                              tr("No se pudo abrir %1; se seguirá intentando").arg(port.trimmed()),
                              tr("Pruebe con otro puerto o reconecte el dispositivo"));
    return opened;
}
