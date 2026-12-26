#ifndef VIDEOSUBSYSTEM_H
#define VIDEOSUBSYSTEM_H

#include <QElapsedTimer>
#include <QJsonArray>
#include <QObject>
#include <QVector>
#include <QThread>
#include <QImage>
#include <QMap>
#include "VideoManager.h"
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

    // Cámaras con imagen en los últimos 2 s, y canales abiertos (modo vuelo).
    int connectedCount() const;
    int channelCount() const { return int(m_channels.size()); }

    // Graba las cámaras conectadas junto a la grabación `csvPath` (rec_X.csv →
    // rec_X_cam1.ts...) y anota en rec_X_video.json cuándo empieza cada archivo.
    // Solo con el backend de ffmpeg por consola, el de los paquetes.
    void startRecording(const QString& csvPath);
    void stopRecording();
    bool isRecording() const { return !m_recordBase.isEmpty(); }

    // Video grabado a la vez que los datos que se reproducen: `utcMs` es la hora de
    // la muestra en pantalla. Relanza ffmpeg solo si hace falta corregir la posición.
    // speed 0 («Máx»): sin video. Devuelve cuántas cámaras tienen video en ese momento.
    int syncPlayback(qint64 utcMs, double speed, bool paused);
    void loadRecordedVideo(const QString& recordingsDir);   // lee los *_video.json
    void stopPlayback();                                    // vuelve a las cámaras

signals:
    void frameReady(int camId, const QImage& frame);
    // Resolución de origen de la cámara (la imagen entregada es siempre 640×360).
    void sourceSizeChanged(int camId, const QSize& size);
    // La cámara muestra video grabado (playing), quieto (held) o la imagen en vivo.
    void playbackChanged(int camId, bool playing, bool held);

private:

    struct VideoChannel {
        VideoManager* manager;
        QThread* thread;
        FrameMailbox mailbox;   // un frame pendiente como mucho
        QElapsedTimer sinceFrame;
        // Reproducción en curso: archivo, desde dónde y a qué velocidad se lanzó.
        QString playing;
        double playFrom = 0.0;
        double playRate = 0.0;    // 0: quieto
        qint64 playedUtcMs = 0;   // la muestra con la que se lanzó
        QElapsedTimer sincePlay;
    };

    void offer(VideoChannel* vc, int camId, const QImage& frame);
    void deliver(int camId);

    struct Recorded { int camera; QString file; qint64 startUtcMs; qint64 endUtcMs; };
    void onRecordingStarted(int camId, const QString& file, qint64 startUtcMs);

    QString m_recordBase;
    QJsonArray m_recordIndex;
    QVector<Recorded> m_recorded;
    QMap<int, VideoChannel*> m_channels;
    QList<quint16> m_ports;
    QString m_ffmpegPath;
    QString m_bind = QStringLiteral("127.0.0.1");
};

#endif // VIDEOSUBSYSTEM_H
