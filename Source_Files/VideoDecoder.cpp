#include "VideoDecoder.h"

#ifdef HAS_FFMPEG
extern "C" {
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
}
#endif

VideoDecoder::VideoDecoder(QObject* parent) : QObject(parent) {}

VideoDecoder::~VideoDecoder()
{
#ifdef HAS_FFMPEG
    sws_freeContext(m_swsCtx);
    av_frame_free(&m_frame);
    avcodec_free_context(&m_codecCtx);
#endif
}

bool VideoDecoder::initDecoder(const AVCodecParameters* params)
{
#ifdef HAS_FFMPEG
    const AVCodec* codec = avcodec_find_decoder(params->codec_id);
    if (!codec)
        return false;
    m_codecCtx = avcodec_alloc_context3(codec);
    m_frame = av_frame_alloc();
    return m_codecCtx && m_frame && avcodec_parameters_to_context(m_codecCtx, params) >= 0
        && avcodec_open2(m_codecCtx, codec, nullptr) >= 0;
#else
    Q_UNUSED(params);
    return false;
#endif
}

void VideoDecoder::decodePacket(AVPacket* packet)
{
#ifdef HAS_FFMPEG
    if (avcodec_send_packet(m_codecCtx, packet) < 0)
        return;

    while (avcodec_receive_frame(m_codecCtx, m_frame) >= 0) {
        const int width = m_frame->width;
        const int height = m_frame->height;
        m_swsCtx = sws_getCachedContext(m_swsCtx, width, height, AVPixelFormat(m_frame->format),
                                       width, height, AV_PIX_FMT_RGB24, SWS_BILINEAR,
                                       nullptr, nullptr, nullptr);
        QImage image(width, height, QImage::Format_RGB888);
        if (!m_swsCtx || image.isNull())
            continue;
        uint8_t* data[4] = {image.bits()};
        const int stride[4] = {int(image.bytesPerLine())};
        if (sws_scale(m_swsCtx, m_frame->data, m_frame->linesize, 0, height, data, stride) > 0)
            emit frameDecoded(image);
    }
#else
    Q_UNUSED(packet);
#endif
}
