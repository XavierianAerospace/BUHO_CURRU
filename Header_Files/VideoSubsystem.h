#ifndef VIDEOSUBSYSTEM_H
#define VIDEOSUBSYSTEM_H

#include <QObject>
#include <QThread>
#include <QImage>
#include <QMap>
#include "VideoManager.h"
#include "VideoDecoder.h"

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
    void stop(int camId);
    void stopAll();

signals:
    void frameReady(int camId, const QImage& frame);

private:

    struct VideoChannel {
        VideoManager* manager;
        VideoDecoder* decoder;
        QThread* thread;
    };

    QMap<int, VideoChannel*> m_channels;
    QList<quint16> m_ports;
    QString m_ffmpegPath;
};

#endif // VIDEOSUBSYSTEM_H
