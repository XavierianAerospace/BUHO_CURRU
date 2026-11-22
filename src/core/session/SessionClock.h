#ifndef SESSIONCLOCK_H
#define SESSIONCLOCK_H

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QTimer>

// Cronómetro de la sesión de adquisición (Etapa 2, ARQ-02).
//
// Antes vivía en la ventana 2D: con solo la ventana 3D abierta el cronómetro no
// avanzaba ni se detectaba la pérdida de señal. Ahora es un servicio del núcleo
// alimentado por las muestras en vivo, con el mismo comportamiento:
//   - la primera muestra arranca el conteo (un tic por segundo);
//   - sin muestras durante `signalTimeoutMs` (30 s) el conteo se detiene y se
//     avisa de "señal perdida"; la siguiente muestra lo reanuda donde iba;
//   - reset() ("Reiniciar") lo vuelve a cero.
class SessionClock : public QObject {
    Q_OBJECT

public:
    explicit SessionClock(QObject* parent = nullptr, int tickMs = 1000, int signalTimeoutMs = 30000);

    void onSample();   // una muestra recibida en vivo
    void reset();
    // Plazo sin muestras tras el que se avisa de "señal perdida" (config:
    // session.signalTimeoutS).
    void setSignalTimeoutMs(int ms) { m_timeout.setInterval(ms); }
    int signalTimeoutMs() const { return m_timeout.interval(); }

    int elapsedSeconds() const { return m_elapsed; }
    bool isRunning() const { return m_tick.isActive(); }
    bool isSignalLost() const { return m_lost; }
    QDateTime startedAt() const { return m_startedAt; }   // hora local de la primera muestra

    static QString format(int seconds);   // "hh:mm:ss"

signals:
    void started(const QDateTime& localTime);
    void elapsedChanged(int seconds);
    void signalLostChanged(bool lost);

private:
    QTimer m_tick;
    QTimer m_timeout;
    int m_elapsed = 0;
    bool m_lost = false;
    QDateTime m_startedAt;
};

#endif // SESSIONCLOCK_H
