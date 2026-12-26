#include "VideoManager.h"
#include "VideoDecoder.h"
#include <QDateTime>
#include <QDebug>
#include <QElapsedTimer>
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
    // Al entrar a mitad de la señal ffmpeg aún no sabe el tamaño; lo dice showinfo con
    // el primer fotograma. La línea «rawvideo» es la salida, siempre de 640×360.
    static const QRegularExpression shown(QStringLiteral("showinfo.*\\bs:(\\d{2,5})x(\\d{2,5})\\b"));
    const QRegularExpressionMatch frame = shown.match(line);
    if (frame.hasMatch())
        return QSize(frame.captured(1).toInt(), frame.captured(2).toInt());
    if (!line.contains(QStringLiteral("Stream #")) || !line.contains(QStringLiteral("Video:")) || line.contains(QStringLiteral("rawvideo")))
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
bool VideoManager::openSocket(QUdpSocket& socket) {
    if (socket.state() == QAbstractSocket::BoundState)
        return true;
    const QString address = m_bind.trimmed().isEmpty() ? QStringLiteral("127.0.0.1") : m_bind.trimmed();
    if (!socket.bind(QHostAddress(address), m_port)) {
        if (!m_portBusyReported) {
            m_portBusyReported = true;
            qWarning().noquote() << QStringLiteral("Video: no se puede abrir el puerto UDP %1 (%2); se reintenta. "
                                                   "¿Hay otra copia de la aplicación abierta?")
                                        .arg(m_port).arg(socket.errorString());
        }
        waitBeforeRetry(2000);
        return false;
    }
    m_portBusyReported = false;
    // Un fotograma grande llega en decenas de paquetes seguidos.
    socket.setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption, 2 * 1024 * 1024);
    return true;
}

void VideoManager::setRecording(const QString& base) {
    QMutexLocker lock(&m_requestMutex);
    m_request.recordBase = base;
}

void VideoManager::setPlayback(const Playback& playback) {
    QMutexLocker lock(&m_requestMutex);
    m_request.playback = playback;
    m_request.playbackGeneration = ++m_playbackGeneration;
}

VideoManager::Request VideoManager::request() const {
    QMutexLocker lock(&m_requestMutex);
    return m_request;
}

QStringList VideoManager::ffmpegArguments(const Playback& playback) {
    // Con el informe (info) para leer la resolución de origen; al registro solo van
    // los avisos y errores, como antes con «warning».
    QStringList args{"-hide_banner", "-loglevel", "level+info", "-nostats"};
    if (playback.file.isEmpty()) {
        // La cámara llega por la entrada estándar (la recibe VideoManager). Sin estos
        // límites ffmpeg analiza 5 s de video antes de dar la primera imagen. (Con
        // «-fflags nobuffer» tiraba lo analizado, con el primer fotograma clave.)
        args << "-analyzeduration" << "1000000" << "-probesize" << "1000000" << "-i" << "pipe:0";
    } else {
        args << "-readrate" << QString::number(playback.rate, 'f', 2)
             << "-ss" << QString::number(playback.offsetS, 'f', 3) << "-i" << playback.file;
    }
    // Un archivo acelerado sale a 30 imágenes por segundo de reloj, no de video.
    const QString fps = playback.file.isEmpty() ? QStringLiteral("fps=30")
                                                : QStringLiteral("fps=%1").arg(30.0 / std::max(0.1, playback.rate), 0, 'f', 3);
    args << "-map" << "0:v:0" << "-an" << "-sn" << "-dn"
         << "-vf" << QStringLiteral("split[a][b];[a]select=eq(n\\,0),showinfo,nullsink;[b]") + fps + QStringLiteral(",scale=640:360:force_original_aspect_ratio=decrease,"
                                          "pad=640:360:(ow-iw)/2:(oh-ih)/2,setsar=1")
         << "-pix_fmt" << "rgb24" << "-f" << "rawvideo" << "pipe:1";
    return args;
}

void TsClock::reset() {
    *this = TsClock();
}

// ffmpeg envía datagramas de 1472 bytes si no se le dice otra cosa (pkt_size): los
// paquetes de 188 quedan partidos entre dos, y un byte 0x47 al principio puede ser
// video. Se trata como un flujo: cuenta un paquete solo si detrás empieza otro.
double TsClock::feed(const QByteArray& datagram) {
    constexpr qsizetype size = 188;
    m_tail += datagram;
    double clock = -1.0;
    qsizetype i = 0;
    while (i + size < m_tail.size()) {
        const bool aligned = m_tail[i] == '\x47' && m_tail[i + size] == '\x47'
                             && (m_synced || i + 2 * size >= m_tail.size() || m_tail[i + 2 * size] == '\x47');
        if (!aligned) {
            m_synced = false;
            ++i;
            continue;
        }
        m_synced = m_seen = true;
        const auto byte = [&](qsizetype n) { return quint64(quint8(m_tail[i + n])); };
        // Campo de adaptación con PCR.
        if ((byte(3) & 0x20) && byte(4) >= 7 && byte(4) <= 183 && (byte(5) & 0x10)) {
            const int pid = int((byte(1) & 0x1F) << 8 | byte(2));
            if (pid != m_pid && ++m_otherPid > 20)
                m_pid = -1;   // el que se seguía ya no llega
            if (m_pid < 0 || pid == m_pid) {
                m_pid = pid;
                m_otherPid = 0;
                clock = double(byte(6) << 25 | byte(7) << 17 | byte(8) << 9 | byte(9) << 1 | byte(10) >> 7) / 90000.0;
            }
        }
        i += size;
    }
    m_tail.remove(0, i);
    return clock;
}

// Escribe lo recibido en el archivo de grabación pedido, desde el primer paquete:
// su hora es la del comienzo del archivo. Empezar o parar no toca la imagen.
void VideoManager::record(const QByteArray& packet, const QString& base) {
    if (base != m_recordingBase) {
        m_recording.close();
        m_recordingBase = base;
        m_tsClock.reset();
        m_streamClockS = -1;
        m_recordedDatagrams = 0;
    }
    if (base.isEmpty())
        return;
    // La cámara se reinició: su reloj volvió atrás o saltó. En un mismo archivo no se
    // podría buscar después el instante de cada dato.
    const double clock = m_tsClock.feed(packet);
    if (clock >= 0) {
        if (m_recording.isOpen() && m_streamClockS >= 0) {
            const double advance = clock - m_streamClockS;
            if (advance < -0.5 || advance > double(m_sinceStreamClock.elapsed()) / 1000.0 + 2.0)
                m_recording.close();
        }
        m_streamClockS = clock;
        m_sinceStreamClock.start();
    }
    if (!m_recording.isOpen()) {
        QString file = base + QStringLiteral(".ts");
        for (int part = 2; QFileInfo::exists(file); ++part)
            file = QStringLiteral("%1_%2.ts").arg(base).arg(part);
        m_recording.setFileName(file);
        if (!m_recording.open(QIODevice::WriteOnly)) {
            qWarning().noquote() << "Video: no se puede grabar en" << file << m_recording.errorString();
            m_recordingBase = QString();   // se vuelve a intentar con el próximo paquete
            return;
        }
        if (clock < 0)
            m_streamClockS = -1;   // el reloj del archivo anterior no sirve de referencia
        emit recordingStarted(file, QDateTime::currentMSecsSinceEpoch());
    }
    if (++m_recordedDatagrams == 50 && !m_tsClock.isTransportStream())
        qWarning().noquote() << QStringLiteral("Video: la cámara del puerto %1 no envía MPEG-TS; la grabación no se podrá "
                                               "reproducir sincronizada").arg(m_port);
    if (m_recording.write(packet) != packet.size() && !m_recordFailed) {
        m_recordFailed = true;
        qWarning().noquote() << "Video: fallo al grabar" << m_recording.fileName() << m_recording.errorString();
    }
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
    qInfo() << "Starting VideoManager FFmpeg CLI receiver on port" << m_port << "using" << ffmpegPath;

    QUdpSocket socket;
    while (m_running.load()) {
        const Request wanted = request();
        const bool playing = wanted.playback.active();
        if (playing) {
            socket.close();          // la cámara no se mira mientras se ve un archivo
            m_recording.close();
        }
        if (wanted.playback.hold) {
            waitBeforeRetry(50);
            continue;
        }
        if (!playing) {
            if (!openSocket(socket))
                continue;
            // Sin señal no se lanza nada: se espera el primer paquete.
            if (!socket.hasPendingDatagrams() && !socket.waitForReadyRead(200))
                continue;
        }

        QProcess process;
        process.setProcessChannelMode(QProcess::SeparateChannels);
        process.start(ffmpegPath, ffmpegArguments(wanted.playback));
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
        QElapsedTimer sincePacket;
        sincePacket.start();
        const int playbackGeneration = wanted.playbackGeneration;

        while (m_running.load() && process.state() != QProcess::NotRunning
               && m_playbackGeneration.load() == playbackGeneration) {
            if (!playing) {
                const QString recordBase = request().recordBase;
                if (recordBase.isEmpty())
                    record(QByteArray(), QString());   // cierra el archivo si se dejó de grabar
                QByteArray packet;
                while (socket.hasPendingDatagrams()) {
                    packet.resize(socket.pendingDatagramSize());
                    const qint64 n = socket.readDatagram(packet.data(), packet.size());
                    if (n <= 0)
                        continue;
                    packet.truncate(n);
                    sincePacket.restart();
                    record(packet, recordBase);
                    // Si ffmpeg no da abasto se descarta video, no memoria.
                    if (process.bytesToWrite() < 8 * 1024 * 1024)
                        process.write(packet);
                }
                if (sincePacket.elapsed() > 3000)
                    break;   // señal perdida
            }
            process.waitForReadyRead(10);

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

            pendingFrameBytes.append(process.readAllStandardOutput());
            while (pendingFrameBytes.size() >= frameSize) {
                const QByteArray frameBytes = pendingFrameBytes.left(frameSize);
                pendingFrameBytes.remove(0, frameSize);
                QImage image(reinterpret_cast<const uchar*>(frameBytes.constData()), outputWidth, outputHeight,
                             outputWidth * bytesPerPixel, QImage::Format_RGB888);
                if (!connected) {
                    connected = true;
                    if (!playing)
                        qInfo().noquote() << QStringLiteral("Video: llega señal al puerto %1").arg(m_port);
                    emit connectionStatusChanged(true);
                }
                emit frameReceived(image.copy());
            }
        }

        if (process.state() != QProcess::NotRunning) {
            process.closeWriteChannel();
            process.terminate();
            if (!process.waitForFinished(200)) {
                process.kill();
                process.waitForFinished(1000);
            }
        }
        m_recording.close();   // la próxima señal empieza otro archivo, con su hora
        emit connectionStatusChanged(false);

        if (playing) {
            // Fin del archivo: queda la última imagen hasta que se pida otra cosa.
            while (m_running.load() && m_playbackGeneration.load() == playbackGeneration)
                QThread::msleep(50);
            continue;
        }
        if (m_running.load() && m_playbackGeneration.load() == playbackGeneration) {
            qInfo().noquote() << QStringLiteral("Video: sin señal en el puerto %1; a la espera").arg(m_port);
            if (!connected)
                waitBeforeRetry(1000);   // llegan datos que ffmpeg no entiende: no insistir sin pausa
        }
    }
}
