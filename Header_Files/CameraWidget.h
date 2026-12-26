#ifndef CAMERAWIDGET_H
#define CAMERAWIDGET_H

#include <QWidget>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QOpenGLTextureBlitter>
#include <QMouseEvent>
#include <QElapsedTimer>
#include <QVector>

// Tarjeta de una cámara en el módulo Trayectoria: la imagen (VideoRenderer,
// OpenGL; la textura se sube solo con un frame nuevo), el estado de la
// conexión, los fps y la resolución medidos de los frames recibidos, y un
// vigilante que muestra «✖ SIN VIDEO» si dejan de llegar frames. Un clic
// (al soltar, sin arrastrar) amplía la cámara.
class CameraWidget : public QWidget {
    Q_OBJECT
public:
    explicit CameraWidget(const QString& cameraName, QWidget* parent = nullptr);
    void setFrame(const QImage& frame);
    // Resolución de la cámara (la del frame es la de la imagen mostrada, 640×360).
    void setSourceSize(const QSize& size);
    void setConnectionStatus(bool connected);
    void setCompactMode(bool compact);
    // Video grabado que se reproduce con los datos: en pausa o al terminar no llegan
    // imágenes y no es una cámara perdida.
    enum class Source { Live, Playing, Held };
    void setSource(Source source);

signals:
    void clicked(CameraWidget* widget);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void handleTimeout();
    void updateStats();

private:
    class VideoRenderer : public QOpenGLWidget, protected QOpenGLFunctions {
    public:
        VideoRenderer(QWidget* parent = nullptr);
        ~VideoRenderer() override;
        void updateFrame(const QImage& frame);
    protected:
        void initializeGL() override;
        void paintGL() override;
    private:
        void cleanupGL();
        QImage m_currentFrame;
        QOpenGLTextureBlitter m_blitter;
        GLuint m_texture = 0;
        bool m_frameChanged = false;   // hay que subir la textura
        QSize m_textureSize;           // tamaño de la textura ya reservada
    };

    QString m_cameraName;
    VideoRenderer* m_videoRenderer;
    QLabel* m_overlayLabel;
    QWidget* m_telemetryFrame;

    // UI-01: antes «Calidad Imagen» y «Calidad Señal», siempre «--%» porque no
    // hay nada que las mida. Ahora, medido de los frames recibidos.
    QLabel* m_labelFps;
    QLabel* m_labelResolution;
    QLabel* m_labelStatus;

    QTimer* m_watchdogTimer;
    QTimer* m_statsTimer;
    QElapsedTimer m_clock;
    QVector<qint64> m_frameTimes;   // instantes (ms) de los frames del último segundo
    QSize m_lastFrameSize;
    QSize m_sourceSize;
    bool m_connectionLost;
    bool m_pressed = false;
    Source m_source = Source::Live;

    void setupUI();
};

#endif // CAMERAWIDGET_H
