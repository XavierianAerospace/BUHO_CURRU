// SessionClock (src/core/session) — Etapa 2, ARQ-02.
//
// El cronómetro de sesión vivía en la ventana 2D; ahora es un servicio del núcleo
// con el mismo comportamiento. Se prueba con intervalos cortos (tic de 20 ms y
// pérdida de señal a los 100–200 ms) en lugar de 1 s y 30 s.
#include "core/session/SessionClock.h"

#include <QSignalSpy>
#include <QtTest>

class TestSessionClock : public QObject
{
    Q_OBJECT

private slots:
    void firstSampleStartsCounting()
    {
        SessionClock clock(nullptr, 20, 1000);
        QSignalSpy started(&clock, &SessionClock::started);
        QVERIFY(!clock.isRunning());
        clock.onSample();
        QCOMPARE(started.count(), 1);
        QVERIFY(clock.isRunning());
        QVERIFY(clock.startedAt().isValid());
        QTRY_VERIFY(clock.elapsedSeconds() >= 3);
        clock.onSample();
        QCOMPARE(started.count(), 1);   // solo la primera muestra arranca la sesión
    }

    // Sin muestras el conteo se detiene y se avisa; la siguiente muestra lo reanuda
    // donde iba (mismo comportamiento que tenía la ventana 2D).
    void signalLossStopsAndResumes()
    {
        SessionClock clock(nullptr, 20, 150);
        QSignalSpy lost(&clock, &SessionClock::signalLostChanged);
        clock.onSample();
        QTRY_VERIFY_WITH_TIMEOUT(clock.isSignalLost(), 3000);
        QVERIFY(!clock.isRunning());
        const int frozen = clock.elapsedSeconds();
        QTest::qWait(100);
        QCOMPARE(clock.elapsedSeconds(), frozen);
        clock.onSample();
        QVERIFY(!clock.isSignalLost());
        QVERIFY(clock.isRunning());
        QTRY_VERIFY(clock.elapsedSeconds() > frozen);
        QCOMPARE(lost.count(), 2);   // perdida y recuperada
        QCOMPARE(lost.at(0).at(0).toBool(), true);
        QCOMPARE(lost.at(1).at(0).toBool(), false);
    }

    void resetStartsANewSession()
    {
        SessionClock clock(nullptr, 20, 1000);
        clock.onSample();
        QTRY_VERIFY(clock.elapsedSeconds() >= 2);
        clock.reset();
        QCOMPARE(clock.elapsedSeconds(), 0);
        QVERIFY(!clock.isRunning());
        QVERIFY(!clock.startedAt().isValid());
        QSignalSpy started(&clock, &SessionClock::started);
        clock.onSample();
        QCOMPARE(started.count(), 1);
    }

    void formatIsHoursMinutesSeconds()
    {
        QCOMPARE(SessionClock::format(0), QString("00:00:00"));
        QCOMPARE(SessionClock::format(3725), QString("01:02:05"));
    }
};

QTEST_GUILESS_MAIN(TestSessionClock)
#include "tst_sessionclock.moc"
