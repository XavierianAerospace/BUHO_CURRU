#ifndef VIDEOSUBSYSTEM_H
#define VIDEOSUBSYSTEM_H

#include <QObject>
#include <QThread>
#include <QImage>
#include <QMap>
#include "VideoManager.h"
#include "VideoDecoder.h"
#include "FrameMailbox.h"

// Recepción de las 4 cámaras (un hilo por canal).
//
// Etapa 2 (ARQ-07): ya no es un singleton que nunca se destruía. Lo crea la raíz
// de composición con la aplicación como propietaria y, al cerrarse, detiene los
// canales de forma ordenada (los procesos ffmpeg del modo CLI se terminan), con
// un tiempo máximo para que la salida nunca se cuelgue.
class VideoSubsystem : public QObject {
    Q_OBJECT
public:
    explicit VideoSubsystem(QObject* parent = nullptr);
    ~VideoSubsystem() override;

    void start(int camId, quint16 port);

    // Configuración (AppConfig: video.ports, video.ffmpegPath).
    void setPorts(const QList<quint16>& ports) { m_ports = ports; }
    QList<quint16> ports() const { return m_ports; }   // cámaras 1..4
    void setFfmpegPath(const QString& path) { m_ffmpegPath = path; }
    void setBindAddress(const QString& address) { m_bind = address; }   // video.bind
    void stop(int camId);
    void stopAll();
    // Recuento del buzón de una cámara (REN-05): recibidos, entregados y
    // descartados porque la interfaz no llegó a tiempo.
    FrameMailbox::Stats stats(int camId) const;
    bool isRunning(int camId) const { return m_channels.contains(camId); }

signals:
    void frameReady(int camId, const QImage& frame);
    // Resolución de origen de la cámara (la imagen entregada es siempre 640×360).
    void sourceSizeChanged(int camId, const QSize& size);

private:

    struct VideoChannel {
        VideoManager* manager;
        VideoDecoder* decoder;
        QThread* thread;
        FrameMailbox mailbox;   // un frame pendiente como mucho
    };

    void offer(VideoChannel* vc, int camId, const QImage& frame);
    void deliver(int camId);

    QMap<int, VideoChannel*> m_channels;
    QList<quint16> m_ports;
    QString m_ffmpegPath;
    QString m_bind = QStringLiteral("127.0.0.1");
};

#endif // VIDEOSUBSYSTEM_H
