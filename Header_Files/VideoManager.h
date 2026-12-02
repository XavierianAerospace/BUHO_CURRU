#ifndef VIDEOMANAGER_H
#define VIDEOMANAGER_H

#include <QObject>
#include <QThread>
#include <QImage>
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

public slots:
    void start();
    void stop();

signals:
    void packetReceived(AVPacket* packet);
    void codecParametersDetected(AVCodecParameters* params);
    void frameReceived(const QImage& frame);
    void connectionStatusChanged(bool connected);

private:
    void runReceptionLoop();
    void runFfmpegCliLoop();

    quint16 m_port;
    QString m_ffmpegPath;
    std::atomic_bool m_running;
    AVFormatContext* m_formatCtx;
};

#endif // VIDEOMANAGER_H
