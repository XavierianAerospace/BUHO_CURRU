#ifndef VIDEOMANAGER_H
#define VIDEOMANAGER_H

#include <QObject>
#include <QThread>
#include <QImage>
#include <QSize>
#include <QFile>
#include <QElapsedTimer>
#include <QMutex>
#include <atomic>

// Receptor UDP de una cámara, en el hilo de su canal (VideoSubsystem): lanza
// ffmpeg.exe, que entrega RGB 640×360 a 30 fps por su salida estándar (modo
// CLI), o lee con libav si se compiló con HAS_FFMPEG.
class QUdpSocket;

// Reloj del emisor (PCR de MPEG-TS), con los datagramas cortados de cualquier forma.
class TsClock {
public:
    double feed(const QByteArray& datagram);   // último PCR que trae (s), o -1
    bool isTransportStream() const { return m_seen; }
    void reset();

private:
    QByteArray m_tail;      // principio de un paquete que sigue en el próximo datagrama
    bool m_synced = false;
    bool m_seen = false;
    int m_pid = -1;         // un solo programa: cada uno lleva su reloj
    int m_otherPid = 0;
};

class VideoManager : public QObject {
    Q_OBJECT
public:
    // ffmpegPath: ruta configurada (video.ffmpegPath o FRECCIA_FFMPEG_PATH); si
    // está vacía o no existe, se busca en el PATH y en las rutas habituales.
    explicit VideoManager(quint16 port = 5600, const QString& ffmpegPath = QString(), QObject* parent = nullptr);
    ~VideoManager();

    // ffmpeg que usaría el receptor (vacío si no hay). También lo usa el
    // autodiagnóstico de la instalación (DeploymentCheck).
    QString findFfmpegExecutable() const;

    // Dirección de escucha UDP (video.bind; por defecto 127.0.0.1). Antes de start().
    void setBindAddress(const QString& address) { m_bind = address; }
    // Entrada de ffmpeg para recibir en `bind`:`port` (SEG-03). Con
    // localaddr, ffmpeg abre el socket en esa dirección (medido con
    // Get-NetUDPEndpoint: 127.0.0.1 → solo este equipo; 0.0.0.0 → todas).
    static QString cliInputUrl(const QString& bind, quint16 port);

    // Resolución de origen en una línea del informe de ffmpeg («Stream #0:0…
    // Video: h264 …, 1280x720, …»); inválida si la línea no es de video. La
    // imagen que llega a la interfaz siempre es 640×360 (se escala y se rellena),
    // así que la de la cámara solo se conoce por aquí.
    static QSize parseSourceSize(const QString& ffmpegLine);
    // true si la línea (con el nivel delante, «[warning] …») es un aviso o un
    // error de ffmpeg, lo único que va al registro.
    static bool isProblemLine(const QString& ffmpegLine);

    // Grabación (video.record): guarda lo que llega de la cámara, tal cual y sin
    // recodificar, en <base>.ts (<base>_2.ts... si la señal se corta). Vacío: deja de
    // grabar. Empieza y para sin tocar la imagen en pantalla.
    void setRecording(const QString& base);
    // Reproduce `file` desde `offsetS` a `rate` veces su velocidad en lugar de la
    // cámara; con `hold`, deja la última imagen. Sin argumentos vuelve a la cámara.
    struct Playback {
        QString file;
        double offsetS = 0.0;
        double rate = 1.0;
        bool hold = false;
        bool active() const { return hold || !file.isEmpty(); }
    };
    void setPlayback(const Playback& playback);
    static QStringList ffmpegArguments(const Playback& playback);

public slots:
    void start();
    void stop();

signals:
    void frameReceived(const QImage& frame);
    void connectionStatusChanged(bool connected);
    void sourceSizeDetected(const QSize& size);
    // Empezó un archivo de grabación; `startUtcMs`, la hora de su primer paquete.
    void recordingStarted(const QString& file, qint64 startUtcMs);

private:
    void runReceptionLoop();
    void runFfmpegCliLoop();
    void waitBeforeRetry(int ms) const;
    // Abre el puerto UDP; false si está ocupado (se avisa una vez y se reintenta).
    bool openSocket(QUdpSocket& socket);
    void record(const QByteArray& packet, const QString& base);
    bool m_portBusyReported = false;

    struct Request {
        QString recordBase;
        Playback playback;
        int playbackGeneration = 0;
    };
    Request request() const;

    mutable QMutex m_requestMutex;
    Request m_request;
    std::atomic_int m_playbackGeneration{0};   // solo cambiar de fuente relanza ffmpeg
    QFile m_recording;          // hilo de video
    QString m_recordingBase;
    bool m_recordFailed = false;
    TsClock m_tsClock;
    int m_recordedDatagrams = 0;
    double m_streamClockS = -1.0;   // último reloj del emisor y cuándo llegó
    QElapsedTimer m_sinceStreamClock;
    quint16 m_port;
    QString m_ffmpegPath;
    QString m_bind = QStringLiteral("127.0.0.1");
    std::atomic_bool m_running{true};  // stop() también puede llegar antes de start()
    bool m_started = false;            // cada canal crea su propio receptor
};

#endif // VIDEOMANAGER_H
