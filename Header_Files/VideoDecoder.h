#ifndef VIDEODECODER_H
#define VIDEODECODER_H

#include <QObject>
#include <QImage>

// Forward declarations for FFmpeg
struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;
struct AVCodecParameters;

// Decodificador libav de una cámara (modo biblioteca, solo con HAS_FFMPEG):
// convierte paquetes en QImage dentro del hilo receptor.
class VideoDecoder : public QObject {
    Q_OBJECT
public:
    explicit VideoDecoder(QObject* parent = nullptr);
    ~VideoDecoder();

    void decodePacket(AVPacket* packet);
    bool initDecoder(const AVCodecParameters* params);

signals:
    void frameDecoded(const QImage& frame);

private:
    AVCodecContext* m_codecCtx = nullptr;
    AVFrame* m_frame = nullptr;
    SwsContext* m_swsCtx = nullptr;
};

#endif // VIDEODECODER_H
