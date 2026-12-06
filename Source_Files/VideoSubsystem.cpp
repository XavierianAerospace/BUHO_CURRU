#include "VideoSubsystem.h"
#include "core/config/AppConfig.h"

#include <QDebug>

#ifdef HAS_FFMPEG
extern "C" {
#include <libavformat/avformat.h>
}
#endif

VideoSubsystem::VideoSubsystem(QObject* parent) : QObject(parent), m_ports(AppConfig().videoPorts()) {
#ifdef HAS_FFMPEG
    avformat_network_init();
#endif
}

VideoSubsystem::~VideoSubsystem() {
    stopAll();
}

void VideoSubsystem::stopAll() {
    // Primero se pide parar a todos los canales (en paralelo) y luego se espera.
    for (VideoChannel* vc : std::as_const(m_channels)) {
        vc->manager->stop();
        vc->thread->quit();
    }
    for (int id : m_channels.keys())
        stop(id);
}

void VideoSubsystem::start(int camId, quint16 port) {
    if (m_channels.contains(camId)) return;

    VideoChannel* vc = new VideoChannel();
    vc->thread = new QThread(this);
    vc->manager = new VideoManager(port, m_ffmpegPath);
    vc->manager->setBindAddress(m_bind);
    vc->decoder = new VideoDecoder();

    vc->manager->moveToThread(vc->thread);
    vc->decoder->moveToThread(vc->thread);

    connect(vc->thread, &QThread::started, vc->manager, &VideoManager::start);
    connect(vc->manager, &VideoManager::packetReceived, vc->decoder, &VideoDecoder::decodePacket);
    connect(vc->manager, &VideoManager::codecParametersDetected, vc->decoder, &VideoDecoder::initDecoder);
    connect(vc->manager, &VideoManager::sourceSizeDetected, this,
            [this, camId](const QSize& size) { emit sourceSizeChanged(camId, size); });
    // REN-05: el frame se deja en el buzón desde el hilo de video y la interfaz
    // recibe un solo aviso por frame pendiente (antes, una señal encolada por
    // frame, sin límite si la interfaz se retrasaba).
    connect(vc->manager, &VideoManager::frameReceived, vc->manager,
            [this, vc, camId](const QImage& frame) { offer(vc, camId, frame); }, Qt::DirectConnection);
    connect(vc->decoder, &VideoDecoder::frameDecoded, vc->decoder,
            [this, vc, camId](const QImage& frame) { offer(vc, camId, frame); }, Qt::DirectConnection);

    m_channels[camId] = vc;
    vc->thread->start();
}

// Hilo de video.
void VideoSubsystem::offer(VideoChannel* vc, int camId, const QImage& frame) {
    if (vc->mailbox.put(frame))
        QMetaObject::invokeMethod(this, [this, camId] { deliver(camId); }, Qt::QueuedConnection);
}

// Hilo de la interfaz: el frame más reciente de la cámara.
void VideoSubsystem::deliver(int camId) {
    const auto it = m_channels.constFind(camId);
    if (it == m_channels.constEnd())
        return;   // el canal se detuvo mientras el aviso esperaba
    QImage frame;
    if (it.value()->mailbox.take(&frame))
        emit frameReady(camId, frame);
}

FrameMailbox::Stats VideoSubsystem::stats(int camId) const {
    const auto it = m_channels.constFind(camId);
    return it == m_channels.constEnd() ? FrameMailbox::Stats() : it.value()->mailbox.stats();
}

void VideoSubsystem::stop(int camId) {
    if (!m_channels.contains(camId)) return;

    VideoChannel* vc = m_channels.take(camId);
    vc->manager->stop();
    vc->thread->quit();
    // El bucle de recepción revisa la parada cada ≤100 ms y termina ffmpeg en ≤2 s.
    if (!vc->thread->wait(5000)) {
        qWarning() << "VideoSubsystem: el canal" << camId << "no se detuvo en 5 s; se abandona";
        return;   // no se destruyen objetos que su hilo podría seguir usando
    }

    delete vc->manager;
    delete vc->decoder;
    delete vc->thread;
    delete vc;
}
