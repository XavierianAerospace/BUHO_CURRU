#include "VideoSubsystem.h"
#include "core/config/AppConfig.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <cmath>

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
    vc->manager->moveToThread(vc->thread);

    connect(vc->thread, &QThread::started, vc->manager, &VideoManager::start);
    connect(vc->manager, &VideoManager::sourceSizeDetected, this,
            [this, camId](const QSize& size) { emit sourceSizeChanged(camId, size); });
    // REN-05: el frame se deja en el buzón desde el hilo de video y la interfaz
    // recibe un solo aviso por frame pendiente (antes, una señal encolada por
    // frame, sin límite si la interfaz se retrasaba).
    connect(vc->manager, &VideoManager::frameReceived, vc->manager,
            [this, vc, camId](const QImage& frame) { offer(vc, camId, frame); }, Qt::DirectConnection);

    connect(vc->manager, &VideoManager::recordingStarted, this,
            [this, camId](const QString& file, qint64 utc) { onRecordingStarted(camId, file, utc); });
    if (isRecording())
        vc->manager->setRecording(QStringLiteral("%1_cam%2").arg(m_recordBase).arg(camId));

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
    it.value()->sinceFrame.start();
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
    delete vc->thread;
    delete vc;
}

int VideoSubsystem::connectedCount() const {
    int n = 0;
    for (const VideoChannel* vc : m_channels)
        n += vc->sinceFrame.isValid() && vc->sinceFrame.elapsed() < 2000 && vc->playing.isEmpty() ? 1 : 0;
    return n;
}

void VideoSubsystem::startRecording(const QString& csvPath) {
#ifdef HAS_FFMPEG
    qWarning() << "Video: la grabación de cámaras necesita el backend de ffmpeg por consola";
    Q_UNUSED(csvPath);
#else
    const QFileInfo csv(csvPath);
    m_recordBase = csv.absoluteDir().filePath(csv.completeBaseName());
    m_recordIndex = QJsonArray();
    for (auto it = m_channels.cbegin(); it != m_channels.cend(); ++it)
        it.value()->manager->setRecording(QStringLiteral("%1_cam%2").arg(m_recordBase).arg(it.key()));
#endif
}

void VideoSubsystem::stopRecording() {
    if (!isRecording())
        return;
    m_recordBase.clear();
    for (VideoChannel* vc : std::as_const(m_channels))
        vc->manager->setRecording(QString());
}

void VideoSubsystem::onRecordingStarted(int camId, const QString& file, qint64 startUtcMs) {
    if (!isRecording())
        return;   // se paró mientras llegaba el aviso
    m_recordIndex.append(QJsonObject{{"camera", camId}, {"file", QFileInfo(file).fileName()}, {"start_utc_ms", double(startUtcMs)}});
    QSaveFile out(m_recordBase + QStringLiteral("_video.json"));
    if (!out.open(QIODevice::WriteOnly)
        || out.write(QJsonDocument(QJsonObject{{"version", 1}, {"videos", m_recordIndex}}).toJson()) < 0 || !out.commit())
        qWarning().noquote() << "Video: no se pudo escribir" << out.fileName() << out.errorString();
}

void VideoSubsystem::loadRecordedVideo(const QString& recordingsDir) {
    m_recorded.clear();
    const QDir dir(recordingsDir);
    for (const QFileInfo& index : dir.entryInfoList({QStringLiteral("*_video.json")}, QDir::Files)) {
        QFile f(index.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QJsonArray videos = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("videos")).toArray();
        for (const QJsonValue& v : videos) {
            const QJsonObject o = v.toObject();
            // Solo el nombre: un índice manipulado no puede abrir otra ruta.
            const QString file = dir.filePath(QFileInfo(o.value(QStringLiteral("file")).toString()).fileName());
            const double start = o.value(QStringLiteral("start_utc_ms")).toDouble();
            if (start > 0 && QFileInfo(file).isFile())
                m_recorded.push_back({o.value(QStringLiteral("camera")).toInt(), file, qint64(start),
                                      QFileInfo(file).lastModified().toMSecsSinceEpoch()});
        }
    }
}

int VideoSubsystem::syncPlayback(qint64 utcMs, double speed, bool paused) {
    int found = 0;
    for (auto it = m_channels.cbegin(); it != m_channels.cend(); ++it) {
        VideoChannel* vc = it.value();
        // El último archivo de esa cámara que empezó antes de la muestra.
        const Recorded* best = nullptr;
        for (const Recorded& r : std::as_const(m_recorded))
            if (r.camera == it.key() && r.startUtcMs <= utcMs + 500 && (!best || r.startUtcMs > best->startUtcMs))
                best = &r;
        // Un archivo que terminó hace mucho no es de este vuelo.
        if (best && utcMs - best->endUtcMs > 5000)
            best = nullptr;
        if (!best) {
            if (!vc->playing.isEmpty()) {
                vc->playing.clear();
                vc->manager->setPlayback({});
                emit playbackChanged(it.key(), false, false);
            }
            continue;
        }
        ++found;
        if (paused || speed <= 0) {
            if (vc->playRate != 0.0 || vc->playing.isEmpty()) {
                vc->playing = best->file;
                vc->playRate = 0.0;
                vc->manager->setPlayback({QString(), 0.0, 1.0, true});
                emit playbackChanged(it.key(), true, true);
            }
            continue;
        }
        const double at = std::max(0.0, double(utcMs - best->startUtcMs) / 1000.0);
        const double expected = vc->playFrom + (vc->sincePlay.isValid() ? double(vc->sincePlay.elapsed()) / 1000.0 : 0.0) * vc->playRate;
        const bool same = vc->playing == best->file && vc->playRate == speed;
        // Los datos no avanzan (hueco en la telemetría): el video sigue por su cuenta.
        const bool stalled = utcMs == vc->playedUtcMs;
        vc->playedUtcMs = utcMs;
        if (same && (stalled || std::fabs(expected - at) < 1.0 + 0.5 * speed))
            continue;
        vc->playing = best->file;
        vc->playFrom = at;
        vc->playRate = speed;
        vc->sincePlay.start();
        vc->manager->setPlayback({best->file, at, speed, false});
        emit playbackChanged(it.key(), true, false);
    }
    return found;
}

void VideoSubsystem::stopPlayback() {
    for (auto it = m_channels.cbegin(); it != m_channels.cend(); ++it) {
        VideoChannel* vc = it.value();
        if (vc->playing.isEmpty())
            continue;
        vc->playing.clear();
        vc->playRate = 0.0;
        vc->manager->setPlayback({});
        emit playbackChanged(it.key(), false, false);
    }
}
