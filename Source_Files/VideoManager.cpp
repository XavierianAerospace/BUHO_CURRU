#include "VideoManager.h"
#include <QDebug>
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
    : QObject(parent), m_port(port), m_ffmpegPath(ffmpegPath), m_running(false), m_formatCtx(nullptr) {
}

VideoManager::~VideoManager() {
    stop();
}

void VideoManager::start() {
    if (m_running.exchange(true)) return;

#ifdef HAS_FFMPEG
    runReceptionLoop();
#else
    runFfmpegCliLoop();
#endif
}

void VideoManager::stop() {
    m_running.store(false);
}

void VideoManager::runReceptionLoop() {
#ifdef HAS_FFMPEG
    qInfo() << "Starting VideoManager FFmpeg reception loop on port" << m_port;
    QString url = QString("udp://%1:%2").arg(m_bind).arg(m_port);   // antes 0.0.0.0 fijo (SEG-03)

    while (m_running.load()) {
        AVDictionary* options = nullptr;
        av_dict_set(&options, "buffer_size", "1048576", 0); // 1M bufsize
        av_dict_set(&options, "fifo_size", "10000", 0);
        av_dict_set(&options, "overrun_nonfatal", "1", 0);
        av_dict_set(&options, "stimeout", "3000000", 0); // 3s timeout

        m_formatCtx = nullptr;
        if (avformat_open_input(&m_formatCtx, url.toStdString().c_str(), nullptr, &options) < 0) {
            av_dict_free(&options);
            qWarning() << "Could not open video stream:" << url << ". Retrying in 2 seconds...";
            emit connectionStatusChanged(false);
            QThread::sleep(2);
            continue;
        }

        if (avformat_find_stream_info(m_formatCtx, nullptr) < 0) {
            qWarning() << "Could not find stream information for" << url << ". Retrying...";
            avformat_close_input(&m_formatCtx);
            av_dict_free(&options);
            QThread::sleep(1);
            continue;
        }

        av_dict_free(&options); // Free if not consumed or partially consumed

        int videoStreamIndex = -1;
        for (unsigned int i = 0; i < m_formatCtx->nb_streams; i++) {
            if (m_formatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
                videoStreamIndex = i;
                break;
            }
        }

        if (videoStreamIndex == -1) {
            qWarning() << "Could not find video stream in" << url;
            avformat_close_input(&m_formatCtx);
            QThread::sleep(1);
            continue;
        }

        // Notify about the codec parameters
        emit codecParametersDetected(m_formatCtx->streams[videoStreamIndex]->codecpar);
        emit connectionStatusChanged(true);

        AVPacket* packet = av_packet_alloc();
        while (m_running.load()) {
            if (av_read_frame(m_formatCtx, packet) >= 0) {
                if (packet->stream_index == videoStreamIndex) {
                    emit packetReceived(packet);
                }
                av_packet_unref(packet);
            } else {
                qWarning() << "Stream read error on" << url << ". Attempting reconnect...";
                emit connectionStatusChanged(false);
                break;
            }
            // Small sleep to avoid CPU saturation if reading is too fast
            QThread::msleep(1);
        }

        av_packet_free(&packet);
        avformat_close_input(&m_formatCtx);
    }
#else
    qWarning() << "FFmpeg NOT enabled. VideoManager will NOT receive real video.";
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
    while (m_running.load()) {
        if (socket.waitForReadyRead(200))
            return true;   // al salir se cierra el socket y ffmpeg abre el puerto
    }
    return false;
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
    const QString videoFilter =
        QString("fps=30,scale=%1:%2:force_original_aspect_ratio=decrease,"
                "pad=%1:%2:(ow-iw)/2:(oh-ih)/2,setsar=1")
            .arg(outputWidth)
            .arg(outputHeight);

    qInfo() << "Starting VideoManager FFmpeg CLI receiver on port" << m_port << "using" << ffmpegPath;

    while (m_running.load()) {
        if (!waitForTraffic())
            continue;
        QProcess process;
        process.setProcessChannelMode(QProcess::SeparateChannels);

        const QStringList args = {
            "-hide_banner",
            // Con el informe (info) para leer la resolución de origen; al
            // registro solo van los avisos y errores, como antes con «warning».
            "-loglevel", "level+info",
            "-nostats",
            "-timeout", "3000000",
            "-i", inputUrl,
            "-an",
            "-sn",
            "-dn",
            "-vf", videoFilter,
            "-pix_fmt", "rgb24",
            "-f", "rawvideo",
            "pipe:1"
        };

        process.start(ffmpegPath, args);
        if (!process.waitForStarted(3000)) {
            qWarning() << "Could not start ffmpeg for UDP video port" << m_port << ":" << process.errorString();
            emit connectionStatusChanged(false);
            QThread::sleep(2);
            continue;
        }

        QByteArray pendingFrameBytes;
        QByteArray pendingLog;
        bool connected = false;
        bool sizeKnown = false;

        while (m_running.load() && process.state() != QProcess::NotRunning) {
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
                    qInfo().noquote() << QStringLiteral("Video: llega señal al puerto %1").arg(m_port);
                    emit connectionStatusChanged(true);
                }
                emit frameReceived(image.copy());
            }
        }

        if (process.state() != QProcess::NotRunning) {
            process.terminate();
            if (!process.waitForFinished(1000)) {
                process.kill();
                process.waitForFinished(1000);
            }
        }

        emit connectionStatusChanged(false);

        if (m_running.load()) {
            qInfo().noquote() << QStringLiteral("Video: sin señal en el puerto %1; a la espera").arg(m_port);
            if (!connected)
                QThread::sleep(1);   // llegan datos que ffmpeg no entiende: no insistir sin pausa
        }
    }
}
