#ifndef VIDEOMANAGER_H
#define VIDEOMANAGER_H

#include <QObject>
#include <QThread>
#include <QImage>
#include <QSize>
#include <atomic>

// Forward declarations for FFmpeg to avoid header dependency in H files
struct AVFormatContext;
struct AVPacket;
struct AVCodecParameters;

// Receptor UDP de una cámara, en el hilo de su canal (VideoSubsystem): lanza
// ffmpeg.exe, que entrega RGB 640×360 a 30 fps por su salida estándar (modo
// CLI), o lee con libav si se compiló con HAS_FFMPEG.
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

public slots:
    void start();
    void stop();

signals:
    void packetReceived(AVPacket* packet);
    void codecParametersDetected(AVCodecParameters* params);
    void frameReceived(const QImage& frame);
    void connectionStatusChanged(bool connected);
    void sourceSizeDetected(const QSize& size);

private:
    void runReceptionLoop();
    void runFfmpegCliLoop();
    // Espera, sin lanzar ffmpeg, a que llegue el primer paquete al puerto.
    // false si se pidió parar o si el puerto no se pudo abrir (se avisa una vez).
    bool waitForTraffic();
    bool m_portBusyReported = false;

    quint16 m_port;
    QString m_ffmpegPath;
    QString m_bind = QStringLiteral("127.0.0.1");
    std::atomic_bool m_running;
    AVFormatContext* m_formatCtx;
};

#endif // VIDEOMANAGER_H
