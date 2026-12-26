#ifndef WINDOWMANAGER_H
#define WINDOWMANAGER_H

#include <QObject>
#include <QTime>
#include <QPointer>

#include <array>
#include <functional>
#include "SensorManager.h"
#include "Theme.h"
#include "core/config/AppConfig.h"
#include "infrastructure/storage/SessionWriter.h"

class Widget;
class Graph3DWindow;
class MainShell;
class NotificationCenter;
class QTimer;
class SessionClock;
class VideoSubsystem;
class FlightMonitor;
class FlightView;
class MobileServer;
class PublicView;
class VoiceAnnouncer;

// Coordinación de la aplicación: estado de sesión (grabación, cronómetro, modo
// archivo, recepción) y registro de ventanas.
//
// Etapa 2 (ARQ-02, ARQ-07): ya no es un singleton. La raíz de composición
// (main.cpp) lo crea y lo inyecta en las ventanas y en la barra superior. La
// grabación, el cronómetro y el diálogo serie funcionan sin ninguna ventana
// concreta abierta.
class WindowManager : public QObject {
    Q_OBJECT

public:
    explicit WindowManager(QObject* parent = nullptr);
    ~WindowManager() override;

    // Configuración (ADR-0008). Sin setConfig rigen los valores por defecto; la
    // raíz de composición inyecta la cargada al arrancar (debe vivir más que
    // este objeto mientras haya bucle de eventos).
    void setConfig(AppConfig* config);
    AppConfig* config() const { return m_config; }

    void setSensorManager(SensorManager* manager);
    SensorManager* sensorManager() const { return m_sensorManager; }

    void setVideoSubsystem(VideoSubsystem* video) { m_video = video; }
    VideoSubsystem* videoSubsystem() const { return m_video; }

    SessionClock* sessionClock() const { return m_clock; }

    enum class View { Dashboard2D, Graphs3D, Flight };
    // Abre (o trae al frente) una vista: como pestaña de la ventana principal si
    // existe (ui.shell) o como ventana propia, como hasta ahora.
    void openView(View view);
    void setShell(MainShell* shell);
    MainShell* shell() const;

    // Modo vuelo: fase, alarmas y voz; ventana, pantalla para el público y celular.
    FlightMonitor* flight() const { return m_flight; }
    VoiceAnnouncer* voice() const { return m_voice; }
    FlightView* flightView() const;
    void registerFlightView(FlightView* view);
    void openPublicView(QWidget* reference = nullptr);
    void openMobileDialog(QWidget* parent = nullptr);
    bool startMobileView(QString* error = nullptr);
    void stopMobileView();
    bool mobileRunning() const;
    QStringList mobileUrls() const;
    // Servidor de la vista móvil: lo crea main.cpp y arranca apagado.
    void setMobileServer(MobileServer* server);
    // Lo que la página del celular muestra ahora mismo.
    QJsonObject mobileState() const;

    // samples.csv de la sesión en curso, o el archivo que se reproduce; vacío si no hay.
    QString currentSamplesPath() const;
    void flushFiles();
    bool storageFailed() const { return m_storageFailed; }

    // Órdenes a la aviónica: pide confirmación y no las envía con el cohete en vuelo.
    bool sendAvionicsCommand(QWidget* parent, const QString& command);

    void registerWidget(Widget* w);
    void registerGraph3D(Graph3DWindow* g);

    Widget* widget() const;
    Graph3DWindow* graph3D() const;

    // Recording logic (REC). Graba cada muestra aceptada en vivo, con precisión
    // completa y en el formato de samples.csv, haya o no ventanas abiertas (DAT-11).
    void iniciarGrabacion();
    void detenerGrabacion();
    bool isRecording() const { return m_recording; }
    QString tiempoGrabacionTexto() const;
    QString archivoGrabacion() const { return m_recordingWriter.samplesPath(); }

    // Reception logic
    void setReceivingEnabled(bool enabled);
    bool isReceivingEnabled() const;

    // Session Timer logic (texto mostrado en la barra superior)
    void setSessionTimerText(const QString& text);
    QString sessionTimerTexto() const { return m_sessionTimer; }

    // Reset logic
    void requestReset();

    // Data handling
    void procesarDatos(const SensorData& data);

    // Mode logic. Al entrar en modo archivo las vistas se vacían: la reproducción
    // empieza su propio eje de tiempo (DAT-13).
    void setModoArchivo(bool enabled, const QString& fileName = "", const QString& path = "");
    bool modoArchivo() const { return m_modoArchivo; }
    QString archivoActual() const { return m_archivoActual; }

    // Centro de notificaciones (Etapa 4, UI-02): fallos del enlace, del
    // almacenamiento, de la reproducción y de los procesos externos.
    NotificationCenter* notifications() const { return m_notifications; }

    // Confirmación de una acción destructiva (Sí/No, «No» por defecto). Las
    // pruebas sustituyen el diálogo con setConfirmer.
    using Confirmer = std::function<bool(QWidget* parent, const QString& title, const QString& text)>;
    void setConfirmer(Confirmer confirmer) { m_confirmer = std::move(confirmer); }
    bool confirm(QWidget* parent, const QString& title, const QString& text) const;

    // Tema (Etapa 4, UI-09): lo aplica a toda la aplicación y avisa a las vistas
    // que dibujan con colores propios (gráficas, vista 3D). Con `persist` se
    // guarda en el archivo del usuario (ui.theme).
    Theme::Mode themeMode() const { return m_theme; }
    void setThemeMode(Theme::Mode mode, bool persist = false);

    // Reproducción (REN-06): velocidad (0 = lo más rápido posible) y pausa.
    void setReplaySpeed(double factor);
    double replaySpeed() const { return m_replaySpeed; }
    void setReplayPaused(bool paused);
    bool isReplayPaused() const { return m_replayPaused; }

    // Serial Dialog (desde cualquier ventana). La elección aceptada se guarda en
    // el archivo de configuración del usuario para el próximo arranque (COM-05).
    void abrirDialogoSerial(QWidget* parent = nullptr);
    // Lo mismo sin diálogo (módulo Configuración): aplica el puerto, lo guarda y,
    // si no abre, lo notifica (la adquisición sigue intentándolo).
    bool aplicarPuertoSerie(const QString& port, int baud);

signals:
    void recordingStatusChanged(bool recording);
    void recordingTimerUpdated(const QString& tiempo);
    void sessionTimerUpdated(const QString& tiempo);
    void receptionStatusChanged(bool enabled);
    void dataResetRequested();
    void modoArchivoChanged(bool enabled, const QString& fileName);
    void themeChanged(Theme::Mode mode);
    void replayProgress(qint64 rows, double seconds, int percent);
    void replayFinished(qint64 rows);

private:
    AppConfig m_defaultConfig;
    AppConfig* m_config = &m_defaultConfig;
    SensorManager* m_sensorManager = nullptr;
    VideoSubsystem* m_video = nullptr;
    SessionClock* m_clock = nullptr;
    QPointer<Widget> m_widget;
    QPointer<Graph3DWindow> m_graph3D;
    // Muestras seguidas con cada campo inválido (fuera del rango de las reglas).
    std::array<int, static_cast<int>(SensorField::Count)> m_invalidRun{};
    void watchInvalidFields(const SensorData& sample);
    QPointer<MainShell> m_shell;
    FlightMonitor* m_flight = nullptr;
    VoiceAnnouncer* m_voice = nullptr;
    QPointer<FlightView> m_flightView;
    QPointer<PublicView> m_publicView;
    MobileServer* m_mobile = nullptr;
    QString m_replayPath;
    qint64 m_replayUtcMs = 0;
    bool m_replayDone = false;
    QTimer* m_videoSync = nullptr;
    bool m_storageFailed = false;

    SessionWriter m_recordingWriter;
    QTimer* m_timerGrabacion = nullptr;
    QTime m_tiempoGrabacion;
    bool m_recording = false;
    bool m_modoArchivo = false;
    QString m_archivoActual;
    double m_replaySpeed = 0.0;
    NotificationCenter* m_notifications = nullptr;
    Confirmer m_confirmer;
    int m_lastLink = -1;
    Theme::Mode m_theme = Theme::Mode::Dark;
    bool m_replayPaused = false;
    QString m_sessionTimer = "00:00:00";
};

#endif // WINDOWMANAGER_H
