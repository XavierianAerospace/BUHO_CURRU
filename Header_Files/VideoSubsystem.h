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
};

#endif // VIDEOSUBSYSTEM_H
