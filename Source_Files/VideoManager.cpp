#include "VideoManager.h"
#include "VideoDecoder.h"
#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QUdpSocket>
#include <QNetworkDatagram>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

#ifdef HAS_FFMPEG
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
}
#endif

VideoManager::VideoManager(quint16 port, const QString& ffmpegPath, QObject* parent)
    : QObject(parent), m_port(port), m_ffmpegPath(ffmpegPath) {
}

VideoManager::~VideoManager() {
    stop();
}

void VideoManager::start() {
    if (m_started || !m_running.load())
        return;
    m_started = true;

#ifdef HAS_FFMPEG
    runReceptionLoop();
#else
    runFfmpegCliLoop();
#endif
}

void VideoManager::stop() {
    m_running.store(false);
}

void VideoManager::waitBeforeRetry(int ms) const {
    constexpr int intervalMs = 50;
    for (int elapsed = 0; elapsed < ms && m_running.load(); elapsed += intervalMs)
        QThread::msleep(intervalMs);
}

void VideoManager::runReceptionLoop() {
#ifdef HAS_FFMPEG
    qInfo() << "Video libav: esperando señal en el puerto" << m_port;
    const QByteArray url = cliInputUrl(m_bind, m_port).toUtf8();

    while (m_running.load()) {
        AVFormatContext* context = avformat_alloc_context();
        if (!context) {
            qWarning() << "Video: no se pudo reservar el contexto de recepción";
            break;
        }
        context->interrupt_callback = {[](void* running) {
            return static_cast<std::atomic_bool*>(running)->load() ? 0 : 1;
        }, &m_running};
        AVDictionary* options = nullptr;
        av_dict_set(&options, "timeout", "3000000", 0);  // plazo UDP, en microsegundos
        const int opened = avformat_open_input(&context, url.constData(), nullptr, &options);
        av_dict_free(&options);
        const int stream = opened >= 0 && avformat_find_stream_info(context, nullptr) >= 0
            ? av_find_best_stream(context, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0) : -1;
        // Los parámetros y los paquetes son prestados. Se consumen aquí antes
        // de liberar el paquete o cerrar el contexto, en el mismo hilo.
        VideoDecoder decoder;
        AVPacket* packet = stream >= 0 && decoder.initDecoder(context->streams[stream]->codecpar)
            ? av_packet_alloc() : nullptr;
        if (packet) {
            QSize sourceSize;
            connect(&decoder, &VideoDecoder::frameDecoded, this, [this, &sourceSize](const QImage& frame) {
                if (sourceSize != frame.size()) {
                    if (sourceSize.isEmpty())
                        emit connectionStatusChanged(true);
                    sourceSize = frame.size();
                    emit sourceSizeDetected(sourceSize);
                }
                emit frameReceived(frame);
            }, Qt::DirectConnection);
            while (m_running.load() && av_read_frame(context, packet) >= 0) {
                if (packet->stream_index == stream)
                    decoder.decodePacket(packet);
                av_packet_unref(packet);
            }
            av_packet_free(&packet);
            emit connectionStatusChanged(false);
        }
        avformat_close_input(&context);
        waitBeforeRetry(1000);
    }
#endif
}

QString VideoManager::cliInputUrl(const QString& bind, quint16 port) {
    const QString address = bind.trimmed().isEmpty() ? QStringLiteral("127.0.0.1") : bind.trimmed();
    return QStringLiteral("udp://%1:0?localport=%2&localaddr=%1&buffer_size=1048576&fifo_size=10000&overrun_nonfatal=1")
        .arg(address)
        .arg(port);
}

QSize VideoManager::parseSourceSize(const QString& line) {
    if (!line.contains(QStringLiteral("Stream #")) || !line.contains(QStringLiteral("Video:")))
        return QSize();
    static const QRegularExpression size(QStringLiteral("(?<![0-9A-Za-z])(\\d{2,5})x(\\d{2,5})(?![0-9A-Za-z])"));
    const QRegularExpressionMatch m = size.match(line.mid(line.indexOf(QStringLiteral("Video:"))));
    return m.hasMatch() ? QSize(m.captured(1).toInt(), m.captured(2).toInt()) : QSize();
}

bool VideoManager::isProblemLine(const QString& line) {
    return line.contains(QStringLiteral("[warning]")) || line.contains(QStringLiteral("[error]"))
           || line.contains(QStringLiteral("[fatal]")) || line.contains(QStringLiteral("[panic]"));
}

QString VideoManager::findFfmpegExecutable() const {
    // Etapa 2: la ruta llega de AppConfig, que ya incluye FRECCIA_FFMPEG_PATH.
    if (!m_ffmpegPath.isEmpty() && QFileInfo::exists(m_ffmpegPath)) {
        return QFileInfo(m_ffmpegPath).absoluteFilePath();
    }

    // SEG-06: el que va junto a la aplicación antes que el del PATH (antes era
    // al revés: cualquier ffmpeg.exe de una carpeta del PATH lo suplantaba).
    // En Windows ffmpeg.exe; en otros sistemas, ffmpeg (antes se buscaba ffmpeg.exe
    // también en Linux, donde nunca existe: visto en la CI de Linux).
#ifdef Q_OS_WIN
    const QString exeName = QStringLiteral("ffmpeg.exe");
#else
    const QString exeName = QStringLiteral("ffmpeg");
#endif
    const QString appDir = QCoreApplication::applicationDirPath();
    for (const QString& bundled : {QDir(appDir).filePath(exeName), QDir(appDir).filePath("ffmpeg/bin/" + exeName)}) {
        if (QFileInfo::exists(bundled))
            return bundled;
    }

    const QString pathExecutable = QStandardPaths::findExecutable("ffmpeg");
    if (!pathExecutable.isEmpty()) {
        return pathExecutable;
    }

    const QStringList candidates = {
        QStringLiteral("C:/ffmpeg/bin/ffmpeg.exe"),
        QStringLiteral("C:/Program Files/ffmpeg/bin/ffmpeg.exe"),
        QStringLiteral("C:/Program Files (x86)/ffmpeg/bin/ffmpeg.exe")
    };

    for (const QString& candidate : candidates) {
        if (QFileInfo::exists(candidate)) {
            return candidate;
        }
    }

    return QString();
}

// Antes ffmpeg se lanzaba siempre y salía a los 3 s sin datos: con las cámaras
// apagadas eran unos 3300 procesos y 1,4 MB de errores por hora (medido en un uso
// real de 5 h con 4 cámaras). Ahora se espera el primer paquete con un socket y
// solo entonces se abre ffmpeg; si la señal se pierde, se vuelve a esperar.
bool VideoManager::waitForTraffic() {
    const QString address = m_bind.trimmed().isEmpty() ? QStringLiteral("127.0.0.1") : m_bind.trimmed();
    QUdpSocket socket;
    if (!socket.bind(QHostAddress(address), m_port)) {
        if (!m_portBusyReported) {
            m_portBusyReported = true;
            qWarning().noquote() << QStringLiteral("Video: no se puede abrir el puerto UDP %1 (%2); se reintenta. "
                                                   "¿Hay otra copia de la aplicación abierta?")
                                        .arg(m_port).arg(socket.errorString());
        }
        for (int i = 0; i < 20 && m_running.load(); ++i)
            QThread::msleep(100);
        return false;
    }
    m_portBusyReported = false;
    const int generation = m_generation.load();
    while (m_running.load() && !requestChanged(generation)) {
        if (socket.waitForReadyRead(200))
            return true;   // al salir se cierra el socket y ffmpeg abre el puerto
    }
    return false;
}

void VideoManager::setRecording(const QString& base) {
    QMutexLocker lock(&m_requestMutex);
    m_request.recordBase = base;
    m_request.generation = ++m_generation;
}

void VideoManager::setPlayback(const Playback& playback) {
    QMutexLocker lock(&m_requestMutex);
    m_request.playback = playback;
    m_request.generation = ++m_generation;
}

VideoManager::Request VideoManager::request() const {
    QMutexLocker lock(&m_requestMutex);
    return m_request;
}

QStringList VideoManager::ffmpegArguments(const QString& inputUrl, const QString& recordFile, const Playback& playback) {
    // Con el informe (info) para leer la resolución de origen; al registro solo van
    // los avisos y errores, como antes con «warning».
    QStringList args{"-hide_banner", "-loglevel", "level+info", "-nostats"};
    if (playback.file.isEmpty()) {
        args << "-timeout" << "3000000" << "-i" << inputUrl;
    } else {
        args << "-readrate" << QString::number(playback.rate, 'f', 2)
             << "-ss" << QString::number(playback.offsetS, 'f', 3) << "-i" << playback.file;
    }
    if (!recordFile.isEmpty())
        args << "-map" << "0:v:0" << "-c" << "copy" << "-f" << "mpegts" << "-y" << recordFile;
    // Un archivo acelerado sale a 30 imágenes por segundo de reloj, no de video.
    const QString fps = playback.file.isEmpty() ? QStringLiteral("fps=30")
                                                : QStringLiteral("fps=%1").arg(30.0 / std::max(0.1, playback.rate), 0, 'f', 3);
    args << "-map" << "0:v:0" << "-an" << "-sn" << "-dn"
         << "-vf" << fps + QStringLiteral(",scale=640:360:force_original_aspect_ratio=decrease,"
                                          "pad=640:360:(ow-iw)/2:(oh-ih)/2,setsar=1")
         << "-pix_fmt" << "rgb24" << "-f" << "rawvideo" << "pipe:1";
    return args;
}

void VideoManager::runFfmpegCliLoop() {
    const QString ffmpegPath = findFfmpegExecutable();
    if (ffmpegPath.isEmpty()) {
        qWarning() << "FFmpeg executable not found. Install ffmpeg or set FRECCIA_FFMPEG_PATH.";
        emit connectionStatusChanged(false);
        return;
    }

    constexpr int outputWidth = 640;
    constexpr int outputHeight = 360;
    constexpr int bytesPerPixel = 3;
    const int frameSize = outputWidth * outputHeight * bytesPerPixel;
    const QString inputUrl = cliInputUrl(m_bind, m_port);
    bool receiving = false;   // había señal: al grabar o dejar de grabar no se vuelve a esperar

    qInfo() << "Starting VideoManager FFmpeg CLI receiver on port" << m_port << "using" << ffmpegPath;

    while (m_running.load()) {
        const Request wanted = request();
        const bool playing = wanted.playback.active();
        if (wanted.playback.hold) {
            waitBeforeRetry(50);
            continue;
        }
        if (!playing && !receiving && !waitForTraffic())
            continue;
        QString recordFile;
        if (!playing && !wanted.recordBase.isEmpty()) {
            recordFile = wanted.recordBase + QStringLiteral(".ts");
            for (int part = 2; QFileInfo::exists(recordFile); ++part)
                recordFile = QStringLiteral("%1_%2.ts").arg(wanted.recordBase).arg(part);
        }
        QProcess process;
        process.setProcessChannelMode(QProcess::SeparateChannels);

        const QStringList args = ffmpegArguments(inputUrl, recordFile, wanted.playback);

        process.start(ffmpegPath, args);
        if (!process.waitForStarted(3000)) {
            qWarning() << "Could not start ffmpeg for UDP video port" << m_port << ":" << process.errorString();
            emit connectionStatusChanged(false);
            waitBeforeRetry(2000);
            continue;
        }

        QByteArray pendingFrameBytes;
        QByteArray pendingLog;
        bool connected = false;
        bool sizeKnown = false;

        while (m_running.load() && process.state() != QProcess::NotRunning && !requestChanged(wanted.generation)) {
            process.waitForReadyRead(100);

            pendingLog.append(process.readAllStandardError());
            for (qsizetype nl = pendingLog.indexOf('\n'); nl >= 0; nl = pendingLog.indexOf('\n')) {
                const QString line = QString::fromLocal8Bit(pendingLog.left(nl)).trimmed();
                pendingLog.remove(0, nl + 1);
                if (!sizeKnown) {
                    const QSize source = parseSourceSize(line);
                    if (source.isValid()) {
                        sizeKnown = true;
                        emit sourceSizeDetected(source);
                    }
                }
                if (isProblemLine(line))
                    qWarning().noquote() << line;
            }

            const QByteArray stdoutBytes = process.readAllStandardOutput();
            if (!stdoutBytes.isEmpty()) {
                pendingFrameBytes.append(stdoutBytes);
            }

            while (pendingFrameBytes.size() >= frameSize) {
                const QByteArray frameBytes = pendingFrameBytes.left(frameSize);
                pendingFrameBytes.remove(0, frameSize);

                QImage image(reinterpret_cast<const uchar*>(frameBytes.constData()),
                             outputWidth,
                             outputHeight,
                             outputWidth * bytesPerPixel,
                             QImage::Format_RGB888);

                if (!connected) {
                    connected = true;
                    if (!playing)
                        qInfo().noquote() << QStringLiteral("Video: llega señal al puerto %1").arg(m_port);
                    if (!recordFile.isEmpty())
                        emit recordingStarted(recordFile, QDateTime::currentMSecsSinceEpoch());
                    emit connectionStatusChanged(true);
                }
                emit frameReceived(image.copy());
            }
        }

        const bool changed = m_running.load() && requestChanged(wanted.generation);
        receiving = changed && connected && !playing;
        if (process.state() != QProcess::NotRunning) {
            // En Windows ffmpeg no atiende terminate(): «q» por su entrada cierra bien
            // el archivo de grabación. El .ts se lee igual si no llega a tiempo.
            process.write("q");
            process.closeWriteChannel();
            if (!recordFile.isEmpty())
                process.waitForFinished(800);
        }
        if (process.state() != QProcess::NotRunning) {
            process.terminate();
            if (!process.waitForFinished(1000)) {
                process.kill();
                process.waitForFinished(1000);
            }
        }

        emit connectionStatusChanged(false);

        if (changed)
            continue;
        if (playing) {
            // Fin del archivo: queda la última imagen hasta que se pida otra cosa.
            while (m_running.load() && !requestChanged(wanted.generation))
                QThread::msleep(50);
            continue;
        }
        if (m_running.load()) {
            qInfo().noquote() << QStringLiteral("Video: sin señal en el puerto %1; a la espera").arg(m_port);
            if (!connected)
                waitBeforeRetry(1000);   // llegan datos que ffmpeg no entiende: no insistir sin pausa
        }
    }
}
