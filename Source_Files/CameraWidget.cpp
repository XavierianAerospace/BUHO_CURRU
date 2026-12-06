#include "CameraWidget.h"
#include <QPainter>
#include <QStyle>
#include <QDateTime>
#include <QPixmap>
#include <cstring>

CameraWidget::CameraWidget(const QString& cameraName, QWidget* parent)
    : QWidget(parent), m_cameraName(cameraName), m_connectionLost(true) {

    setupUI();
    setCursor(Qt::PointingHandCursor);
    setToolTip("Clic para ampliar esta cámara; otro clic vuelve a la vista con todas.");
    m_clock.start();

    m_watchdogTimer = new QTimer(this);
    m_watchdogTimer->setInterval(3000);
    connect(m_watchdogTimer, &QTimer::timeout, this, &CameraWidget::handleTimeout);

    // Los fps se recalculan una vez por segundo (no con cada frame).
    m_statsTimer = new QTimer(this);
    m_statsTimer->setInterval(1000);
    connect(m_statsTimer, &QTimer::timeout, this, &CameraWidget::updateStats);

    handleTimeout();
}

void CameraWidget::setupUI() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(5, 5, 5, 5);

    m_videoRenderer = new VideoRenderer(this);
    m_videoRenderer->setMinimumHeight(50);
    m_videoRenderer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    mainLayout->addWidget(m_videoRenderer);

    // Telemetry Panel
    m_telemetryFrame = new QFrame(this);
    m_telemetryFrame->setProperty("role", "card");
    QGridLayout* teleLayout = new QGridLayout(m_telemetryFrame);

    m_labelFps = new QLabel("Video: -- fps", m_telemetryFrame);
    m_labelFps->setObjectName("cameraFps");
    m_labelResolution = new QLabel("Resolución: --", m_telemetryFrame);
    m_labelResolution->setObjectName("cameraResolution");
    m_labelStatus = new QLabel("✖ Estado: DESCONECTADO", m_telemetryFrame);
    m_labelStatus->setObjectName("cameraStatus");
    m_labelStatus->setProperty("level", "crit");

    teleLayout->addWidget(new QLabel("CAM: " + m_cameraName), 0, 0);
    teleLayout->addWidget(m_labelStatus, 0, 1);
    teleLayout->addWidget(m_labelFps, 1, 0);
    teleLayout->addWidget(m_labelResolution, 1, 1);

    mainLayout->addWidget(m_telemetryFrame);

    m_overlayLabel = new QLabel("✖ SIN VIDEO", m_videoRenderer);   // UI-11: antes en inglés
    m_overlayLabel->setAlignment(Qt::AlignCenter);
    m_overlayLabel->setStyleSheet("background-color: rgba(248, 81, 73, 70); color: white; font-size: 15pt; font-weight: bold; border: 2px solid #F85149;");
    m_overlayLabel->setVisible(false);
    // El aviso cubre siempre la imagen, también cuando cambia de tamaño sin que
    // cambie la tarjeta (al pasar a miniatura cambian los márgenes).
    m_videoRenderer->installEventFilter(this);
}

bool CameraWidget::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_videoRenderer && event->type() == QEvent::Resize)
        m_overlayLabel->setGeometry(m_videoRenderer->rect());
    return QWidget::eventFilter(watched, event);
}

void CameraWidget::paintEvent(QPaintEvent* event) {
    QWidget::paintEvent(event);
    if (m_connectionLost) {
        QPainter painter(this);
        painter.setPen(QPen(Qt::red, 4));
        painter.drawRect(rect().adjusted(2, 2, -2, -2));
    }
}

void CameraWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    m_overlayLabel->setGeometry(m_videoRenderer->rect());
}

// El clic cuenta al soltar dentro de la tarjeta, como un botón: así un
// arrastre que empieza en una miniatura mueve el recuadro y no cambia de cámara.
void CameraWidget::mousePressEvent(QMouseEvent* event) {
    m_pressed = event->button() == Qt::LeftButton;
    event->accept();
}

void CameraWidget::mouseReleaseEvent(QMouseEvent* event) {
    const bool wasPressed = m_pressed;
    m_pressed = false;
    if (wasPressed && event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()))
        emit clicked(this);
}

void CameraWidget::setFrame(const QImage& frame) {
    // Frame reception also counts as a heartbeat
    if (m_connectionLost) {
        setConnectionStatus(true);
    }

    m_videoRenderer->updateFrame(frame);
    m_watchdogTimer->start();

    m_frameTimes.append(m_clock.elapsed());
    if (frame.size() != m_lastFrameSize && !m_sourceSize.isValid()) {
        m_lastFrameSize = frame.size();
        m_labelResolution->setText(QString("Resolución: %1×%2").arg(frame.width()).arg(frame.height()));
    }
    if (!m_statsTimer->isActive()) {
        updateStats();
        m_statsTimer->start();
    }
}

void CameraWidget::setSourceSize(const QSize& size) {
    m_sourceSize = size;
    if (size.isValid())
        m_labelResolution->setText(QString("Resolución: %1×%2").arg(size.width()).arg(size.height()));
}

// Frames recibidos en el último segundo.
void CameraWidget::updateStats() {
    const qint64 now = m_clock.elapsed();
    while (!m_frameTimes.isEmpty() && now - m_frameTimes.constFirst() > 1000)
        m_frameTimes.removeFirst();
    m_labelFps->setText(QString("Video: %1 fps").arg(m_frameTimes.size()));
}

void CameraWidget::setConnectionStatus(bool connected) {
    if (connected) {
        m_connectionLost = false;
        m_overlayLabel->setVisible(false);
        m_labelStatus->setText("✔ Estado: CONECTADO");
        m_labelStatus->setProperty("level", "ok");
        m_labelStatus->style()->unpolish(m_labelStatus);
        m_labelStatus->style()->polish(m_labelStatus);
    } else {
        handleTimeout();
    }
    update();
}

void CameraWidget::setCompactMode(bool compact) {
    if (compact) {
        m_telemetryFrame->hide();
        layout()->setContentsMargins(0, 0, 0, 0);
        m_overlayLabel->setStyleSheet("background-color: rgba(248, 81, 73, 70); color: white; font-size: 9pt; font-weight: bold; border: 1px solid #F85149;");
    } else {
        m_telemetryFrame->show();
        layout()->setContentsMargins(5, 5, 5, 5);
        m_overlayLabel->setStyleSheet("background-color: rgba(248, 81, 73, 70); color: white; font-size: 15pt; font-weight: bold; border: 2px solid #F85149;");
    }
}

void CameraWidget::handleTimeout() {
    m_connectionLost = true;
    m_overlayLabel->setGeometry(m_videoRenderer->rect());
    m_overlayLabel->setVisible(true);
    m_labelStatus->setText("✖ Estado: DESCONECTADO");
    m_labelStatus->setProperty("level", "crit");
    m_labelStatus->style()->unpolish(m_labelStatus);
    m_labelStatus->style()->polish(m_labelStatus);
    m_statsTimer->stop();
    m_frameTimes.clear();
    m_lastFrameSize = QSize();
    m_sourceSize = QSize();   // al volver el video, ffmpeg la informa de nuevo
    m_labelFps->setText("Video: -- fps");
    m_labelResolution->setText("Resolución: --");
    update();
}

// === VideoRenderer Implementation ===

CameraWidget::VideoRenderer::VideoRenderer(QWidget* parent)
    : QOpenGLWidget(parent), m_texture(0), m_hasFrame(false) {
}

void CameraWidget::VideoRenderer::updateFrame(const QImage& frame) {
    QImage rgbFrame = frame.convertToFormat(QImage::Format_RGB888);

    if (rgbFrame.bytesPerLine() != rgbFrame.width() * 3) {
        QImage packedFrame(rgbFrame.width(), rgbFrame.height(), QImage::Format_RGB888);
        const int packedLineSize = packedFrame.width() * 3;
        for (int y = 0; y < rgbFrame.height(); ++y) {
            std::memcpy(packedFrame.scanLine(y), rgbFrame.constScanLine(y), packedLineSize);
        }
        rgbFrame = packedFrame;
    }

    m_currentFrame = rgbFrame;
    m_hasFrame = true;
    m_frameChanged = true;
    update();
}

void CameraWidget::VideoRenderer::initializeGL() {
    initializeOpenGLFunctions();
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glEnable(GL_TEXTURE_2D);
    glGenTextures(1, &m_texture);
    glBindTexture(GL_TEXTURE_2D, m_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

void CameraWidget::VideoRenderer::paintGL() {
    glClear(GL_COLOR_BUFFER_BIT);
    if (!m_hasFrame) return;

    glBindTexture(GL_TEXTURE_2D, m_texture);
    // REN-05: la textura se sube solo con un frame nuevo (antes, en cada repintado,
    // también al mover el ratón o redimensionar), y se reutiliza si no cambia de tamaño.
    if (m_frameChanged) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (m_currentFrame.size() != m_textureSize) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, m_currentFrame.width(), m_currentFrame.height(), 0, GL_RGB,
                         GL_UNSIGNED_BYTE, m_currentFrame.constBits());
            m_textureSize = m_currentFrame.size();
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_currentFrame.width(), m_currentFrame.height(), GL_RGB,
                            GL_UNSIGNED_BYTE, m_currentFrame.constBits());
        }
        m_frameChanged = false;
    }

    glBegin(GL_QUADS);
    glTexCoord2f(0, 1); glVertex2f(-1, -1);
    glTexCoord2f(1, 1); glVertex2f(1, -1);
    glTexCoord2f(1, 0); glVertex2f(1, 1);
    glTexCoord2f(0, 0); glVertex2f(-1, 1);
    glEnd();
}

void CameraWidget::VideoRenderer::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
}
