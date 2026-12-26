// LineFramer (src/core/telemetry/LineFramer.cpp) — Etapa 2, COM-13.
//
// En la Etapa 0, SerialReader acumulaba bytes sin límite mientras no llegara un
// '\n' (p. ej. con los baudios equivocados). Ahora una línea de más de 1 KB se
// descarta hasta el siguiente '\n' y la memoria pendiente queda acotada.
#include "core/telemetry/LineFramer.h"

#include <QtTest>

class TestLineFramer : public QObject
{
    Q_OBJECT

private slots:
    void splitsCompleteLinesAndKeepsTerminators()
    {
        LineFramer f;
        const LineFramer::Result r = f.feed("a,b\r\nc,d\n");
        QCOMPARE(r.lines, (QList<QByteArray>{"a,b\r\n", "c,d\n"}));
        QVERIFY(r.overlong.isEmpty());
        QCOMPARE(f.pendingBytes(), 0);
    }

    void partialLineWaitsForItsNewline()
    {
        LineFramer f;
        QVERIFY(f.feed("4.6283").lines.isEmpty());
        QCOMPARE(f.pendingBytes(), 6);
        QCOMPARE(f.feed("4567,-74\n").lines, (QList<QByteArray>{"4.62834567,-74\n"}));
        QCOMPARE(f.pendingBytes(), 0);
    }

    void lineOfExactlyTheLimitIsAccepted()
    {
        LineFramer f;
        const QByteArray line = QByteArray(LineFramer::kMaxLineBytes, 'a') + "\n";
        QCOMPARE(f.feed(line).lines, (QList<QByteArray>{line}));
        QCOMPARE(f.discardedLines(), quint64(0));
    }

    void overlongLineIsDiscardedAndReported()
    {
        LineFramer f;
        const LineFramer::Result r = f.feed(QByteArray(2000, 'z') + "\nsiguiente\n");
        QCOMPARE(r.lines, (QList<QByteArray>{"siguiente\n"}));
        QCOMPARE(r.overlong.size(), 1);
        QCOMPARE(r.overlong.first(), QByteArray(LineFramer::kMaxLineBytes, 'z'));
        QCOMPARE(f.discardedLines(), quint64(1));
    }

    // Flujo sin '\n' (baudios equivocados): la memoria pendiente no crece y el
    // resto de esa "línea" se descarta hasta el próximo '\n'.
    void unterminatedFloodKeepsMemoryBounded()
    {
        LineFramer f;
        int overlong = 0;
        for (int i = 0; i < 1000; ++i) {
            const LineFramer::Result r = f.feed(QByteArray(512, char(0xA5)));
            QVERIFY(r.lines.isEmpty());
            overlong += int(r.overlong.size());
            QVERIFY2(f.pendingBytes() <= LineFramer::kMaxLineBytes,
                     qPrintable(QString("pendientes: %1").arg(f.pendingBytes())));
        }
        QCOMPARE(overlong, 1);   // una sola línea (nunca terminó)
        QCOMPARE(f.discardedLines(), quint64(1));

        const LineFramer::Result r = f.feed("cola\nvalida\n");
        QCOMPARE(r.lines, (QList<QByteArray>{"valida\n"}));
    }

    // Una línea larga que llega en trozos se cuenta una sola vez.
    void overlongLineInChunksIsCountedOnce()
    {
        LineFramer f;
        for (int i = 0; i < 5; ++i)
            QVERIFY(f.feed(QByteArray(400, 'q')).lines.isEmpty());
        QCOMPARE(f.feed("q\nok\n").lines, (QList<QByteArray>{"ok\n"}));
        QCOMPARE(f.discardedLines(), quint64(1));
    }

    // Al reabrir el puerto se descarta la línea a medias de la conexión anterior.
    void resetDropsThePartialLine()
    {
        LineFramer f;
        f.feed("a medias");
        f.reset();
        QCOMPARE(f.pendingBytes(), 0);
        QCOMPARE(f.feed("nueva\n").lines, (QList<QByteArray>{"nueva\n"}));
    }

    // Al abrir el puerto, el final de una trama empezada va aparte.
    void firstFragmentAfterOpeningIsNotALine()
    {
        LineFramer f;
        f.reset(true);
        QVERIFY(f.feed("0.90,1.5").lines.isEmpty());
        const LineFramer::Result r = f.feed("0,18\na,b\n");
        QCOMPARE(r.partial, QByteArray("0.90,1.50,18"));
        QCOMPARE(r.lines, QList<QByteArray>{"a,b\n"});
        QVERIFY(f.feed("c,d\n").partial.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestLineFramer)
#include "tst_lineframer.moc"
