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
// convierte paquetes en QImage. El build actual usa el modo CLI de
// VideoManager y no lo compila con FFmpeg (COM-08).
class VideoDecoder : public QObject {
    Q_OBJECT
public:
    explicit VideoDecoder(QObject* parent = nullptr);
    ~VideoDecoder();

public slots:
    void decodePacket(AVPacket* packet);
    void initDecoder(AVCodecParameters* params);

signals:
    void frameDecoded(const QImage& frame);

private:
    void initCodec();
    void cleanup();

    AVCodecContext* m_codecCtx;
    AVFrame* m_frame;
    AVFrame* m_rgbFrame;
    SwsContext* m_swsCtx;
    unsigned char* m_rgbBuffer;
    int m_bufferSize;

    int m_currentWidth;
    int m_currentHeight;
    int m_currentPixFmt;
};

#endif // VIDEODECODER_H
