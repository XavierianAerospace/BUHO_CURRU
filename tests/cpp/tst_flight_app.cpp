// Modo vuelo dentro de la aplicación (2026-12-25): alarmas y eventos, lista previa,
// ventana, informe PDF, KML, comparación, vista móvil, órdenes a la aviónica y
// grabación de cámaras. Con la adquisición real y el doble del puerto serie.
#include "BuhoTestSupport.h"
#include "AppCommands.h"
#include "CompareView.h"
#include "FakeProbes.h"
#include "FlightMonitor.h"
#include "FlightReport.h"
#include "FlightView.h"
#include "InicioWindow.h"
#include "UiLanguage.h"
#include "NotificationCenter.h"
#include "PreflightChecks.h"
#include "PublicView.h"
#include "SensorManager.h"
#include "SessionsView.h"
#include "VideoSubsystem.h"
#include "VoiceAnnouncer.h"
#include "WindowManager.h"
#include "widget.h"
#include "core/flight/PhaseAlerts.h"
#include "core/quality/SamplePipeline.h"
#include "core/telemetry/CommandLink.h"
#include "core/telemetry/TelemetryParser.h"
#include "infrastructure/serial/SerialReader.h"
#include "infrastructure/publish/MobileServer.h"
#include "infrastructure/storage/FlightAnalysis.h"
#include "infrastructure/storage/SessionTools.h"
#include "infrastructure/storage/SessionWriter.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QCheckBox>
#include <QImage>
#include <QJsonArray>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QTranslator>
#include <QUdpSocket>
#include <QUrl>
#include <QXmlStreamReader>
#include <QtTest>

#include <cmath>

using namespace buho_test;

namespace {

constexpr double kPadLat = 4.6286, kPadLon = -74.0646;

// Trama ampliada con el CRC, como la enviaría el firmware.
QByteArray frame(double height, double eastM = 0, int packet = 0, int deploy = 1, double battery = 8.1, double pitch = 90)
{
    const GeoMath::Point p = GeoMath::destination({kPadLat, kPadLon}, 90, eastM);
    QByteArray f = QByteArray::number(p.latitude, 'f', 7) + ',' + QByteArray::number(p.longitude, 'f', 7)
                   + ",2026-12-25,12:00:00,1.00,10,0.90,0.00," + QByteArray::number(pitch, 'f', 2) + ",35.00,90,90,90,90,"
                   + QByteArray::number(height, 'f', 2) + ",744.50,18.00," + QByteArray::number(battery, 'f', 2) + ",-80,"
                   + QByteArray::number(deploy) + ',' + QByteArray::number(packet);
    return f + '*' + QByteArray::number(telemetryCrc16(f), 16).toUpper().rightJustified(4, '0');
}

SensorData parsed(const QByteArray& line, double t)
{
    SensorData s;
    const bool ok = parseTelemetryLine(line, s).status == ParseStatus::Ok;
    Q_ASSERT(ok);
    Q_UNUSED(ok);
    s.rxMonoNs = int64_t(t * 1e9);
    s.rxUtcMs = 1795000000000 + int64_t(t * 1000);
    s.seq = uint64_t(t * 5) + 1;
    return s;
}

// Altura de un vuelo corto: 5 s en la rampa, apogeo de 459 m a los 14,2 s y caída.
double heightAt(double t, double fall)
{
    if (t < 5) return 0;
    const double u = t - 5, up = 90 / 9.81;
    if (u < up) return 90 * u - 9.81 * u * u / 2;
    return std::max(0.0, 90 * up / 2 - fall * (u - up));
}

// samples.csv de un vuelo completo en `dir`.
QString writeFlight(const QString& dir, double fall = 10, bool link = true)
{
    SessionWriter w;
    SessionWriter::Manifest m;
    m.operatorName = "Prueba";
    if (!w.openSessionAt(dir, QDateTime::fromMSecsSinceEpoch(1795000000000), m))
        return QString();
    for (int i = 0; i < 5 * 85; ++i) {
        const double t = i / 5.0;
        SensorData s = parsed(frame(heightAt(t, fall), t > 14 ? 3 * (std::min(t, 60.0) - 14) : 0, i + (i > 100 ? 4 : 0)), t);
        if (!link)
            s.link = LinkData();
        w.writeSample(s);
    }
    w.close();
    return dir + "/samples.csv";
}

struct Rig {
    Workspace ws;
    AppConfig config;
    TelemetryBus bus;
    SensorManager manager{&bus};
    WindowManager windows;
    QStringList spoken;
    bool answer = true;
    QStringList confirmations;

    explicit Rig(const QJsonObject& values = {}, bool open = true)
    {
        config.setUserFile(ws.configFile());
        QStringList warnings;
        config.applyObject("prueba", values, &warnings);
        resetProbes();
        serialOpenSucceeds() = open;
        windows.setConfig(&config);
        windows.setSensorManager(&manager);
        windows.flight()->setAnnouncer([this](const QString& t, FlightMonitor::Tone) { spoken << t; });
        windows.setConfirmer([this](QWidget*, const QString& title, const QString&) {
            confirmations << title;
            return answer;
        });
        manager.setCommandsEnabled(config.commandsEnabled());
        manager.start();
    }
    ~Rig() { manager.shutdown(); }
    // Vuelo completo por el modo vuelo, con el reloj de la muestra.
    void fly(double until, double fall = 10, bool replayed = false)
    {
        for (int i = 0; i / 5.0 <= until; ++i) {
            SensorData s = parsed(frame(heightAt(i / 5.0, fall), 0, i), i / 5.0);
            s.replayed = replayed;
            windows.flight()->onSample(s);
        }
    }
    QStringList notes() const
    {
        QStringList out;
        for (const Notification& n : windows.notifications()->all())
            if (n.source == "Vuelo")
                out << n.text;
        return out;
    }
};

QByteArray httpGet(quint16 port, const QByteArray& request)
{
    QTcpSocket s;
    s.connectToHost(QHostAddress::LocalHost, port);
    if (!s.waitForConnected(3000))
        return {};
    s.write(request);
    QByteArray all;
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < 3000 && s.state() == QAbstractSocket::ConnectedState) {
        QTest::qWait(10);
        all += s.readAll();
    }
    return all + s.readAll();
}

quint16 freeUdpPort()
{
    QUdpSocket s;
    s.bind(QHostAddress::LocalHost, 0);
    return s.localPort();
}

} // namespace

class TestFlightApp : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        qRegisterMetaType<SensorData>();
        QLocale::setDefault(QLocale(QLocale::Spanish, QLocale::Colombia));
    }

    // --- Trama ampliada
    void extendedFrame()
    {
        QCOMPARE(telemetryCrc16("123456789"), quint16(0x29B1));   // valor de referencia de la norma
        SensorData s;
        QCOMPARE(parseTelemetryLine(frame(12.5, 0, 77, 2, 7.42), s).status, ParseStatus::Ok);
        QCOMPARE(s.link.batteryV, 7.42f);
        QCOMPARE(s.link.rssiDbm, -80.0f);
        QCOMPARE(s.link.deploy, int(LinkData::Drogue));
        QCOMPARE(s.link.packet, int64_t(77));
        QByteArray bad = frame(12.5);
        bad[3] = bad[3] == '6' ? '7' : '6';
        QCOMPARE(parseTelemetryLine(bad, s).status, ParseStatus::ChecksumError);
        QCOMPARE(QString(parseStatusName(ParseStatus::ChecksumError)), QString("crc_error"));
        QCOMPARE(parseTelemetryLine(frame17() + "*ZZZZ", s).status, ParseStatus::ChecksumError);
        // Las tramas de siempre no cambian: ni los 17 campos ni los adicionales sueltos.
        SensorData plain;
        QCOMPARE(parseTelemetryLine(frame17() + ",1,2", plain).status, ParseStatus::Ok);
        QVERIFY(!plain.link.any());
        // Un campo de enlace ilegible no descarta la posición ni la altura.
        SensorData partial;
        QCOMPARE(parseTelemetryLine(frame17() + ",,x,9,5", partial).status, ParseStatus::Ok);
        QVERIFY(std::isnan(partial.link.batteryV) && std::isnan(partial.link.rssiDbm) && partial.link.deploy == -1);
        QCOMPARE(partial.link.packet, int64_t(5));
    }

    // Desde que llega una trama con CRC, una a la que le cortaron el final no pasa.
    void truncatedFrameIsRejectedOnceCrcIsSeen()
    {
        DataCleaner cleaner;
        CrcPolicy crc;
        SensorData s;
        const QByteArray good = frame(723.69);
        const QByteArray cut = good.left(good.indexOf("723.69") + 1);   // «...,90,7»
        QVERIFY(validateLine(cut, s, cleaner, &crc).accepted());        // sin CRC no se puede saber
        QVERIFY(validateLine(good, s, cleaner, &crc).accepted());
        s = SensorData();
        QCOMPARE(validateLine(cut, s, cleaner, &crc).status, ParseStatus::ChecksumError);
        QVERIFY(std::isnan(s.AltDiff));                                 // y no deja nada en la muestra
        // Otro transmisor, sin CRC: tras unas cuantas seguidas deja de exigirse.
        int rejected = 0;
        while (!validateLine(cut, s, cleaner, &crc).accepted() && rejected < 100)
            ++rejected;
        QCOMPARE(rejected, CrcPolicy::kMaxMissing - 2);
    }

    // La trama ampliada que empieza tarde no pierde sus columnas.
    void linkColumnsCanAppearLater()
    {
        Workspace ws;
        SessionWriter w;
        QVERIFY(w.openSessionAt(ws.path("tarde"), QDateTime::currentDateTimeUtc(), {}));
        for (int i = 0; i < 50; ++i) {
            SensorData s = parsed(frame(1, 0, i), i / 5.0);
            if (i < 20)
                s.link = LinkData();
            w.writeSample(s);
        }
        w.close();
        const TelemetryCsv::ReadResult r = TelemetryCsv::readFile(ws.path("tarde/samples.csv"));
        QCOMPARE(int(r.rows.size()), 50);
        QCOMPARE(r.skippedLines, 0);
        QVERIFY(!r.rows[19].link.any());
        QCOMPARE(r.rows[20].link.packet, int64_t(20));
        QCOMPARE(r.rows[49].link.packet, int64_t(49));
        QCOMPARE(QDir(ws.path("tarde")).entryList({"*.tmp"}).size(), 0);
    }

    // Reiniciar durante REC sigue en otro archivo: en uno solo el reloj volvería atrás.
    void restartSplitsTheRecording()
    {
        Rig rig;
        rig.manager.processRawData(frame(0) + "\n");
        rig.windows.iniciarGrabacion();
        const QString first = rig.windows.archivoGrabacion();
        rig.windows.requestReset();
        QTRY_VERIFY(rig.windows.archivoGrabacion() != first);
        QVERIFY(rig.windows.isRecording());
        rig.windows.detenerGrabacion();
        QCOMPARE(QDir(rig.ws.dataDir() + "/recordings").entryList({"rec_*.csv"}).size(), 2);
    }

    // Abrir otro archivo a mitad de una reproducción: el segundo se ve entero.
    void secondReplayIsNotDiscarded()
    {
        Rig rig;
        const QString samples = writeFlight(rig.ws.path("a"));
        for (int round = 0; round < 2; ++round) {
            QVERIFY(AppCommands::openReplayFile(&rig.windows, samples));
            if (round == 0)
                QTest::qWait(30);   // a medias
        }
        QTRY_COMPARE_WITH_TIMEOUT(rig.windows.flight()->state().phase, FlightPhase::Landed, 10000);
        QCOMPARE(rig.windows.flight()->events().size(), std::size_t(3));
        QVERIFY(std::fabs(rig.windows.flight()->state().maxHeight - 412.8) < 2);
        QCOMPARE(rig.windows.currentSamplesPath(), QFileInfo(samples).absoluteFilePath());
    }

    // Las columnas del enlace van y vuelven del disco, y no aparecen sin ellas.
    void linkColumnsRoundTrip()
    {
        Workspace ws;
        const QString with = writeFlight(ws.path("con"));
        const QString without = writeFlight(ws.path("sin"), 10, false);
        QVERIFY(readLines(with).first().endsWith("quality,batt_v,rssi_dbm,deploy,packet"));
        QVERIFY(readLines(without).first().endsWith("quality"));
        const TelemetryCsv::ReadResult r = TelemetryCsv::readFile(with);
        QCOMPARE(int(r.rows.size()), 425);
        QCOMPARE(r.rows[3].link.packet, int64_t(3));
        QCOMPARE(r.rows[3].link.batteryV, 8.1f);
        QVERIFY(!TelemetryCsv::readFile(without).rows[3].link.any());
    }

    // --- Alarmas y eventos
    void phasesAreAnnouncedLoggedAndNotified()
    {
        Rig rig;
        rig.fly(75);
        QCOMPARE(rig.spoken.size(), 3);
        QCOMPARE(rig.spoken[0], QString("Despegue"));
        QVERIFY2(rig.spoken[1].startsWith("Apogeo: 41"), qPrintable(rig.spoken[1]));   // 412,8 m
        QVERIFY(rig.spoken[2].startsWith("Aterrizaje a 0 m de la rampa"));
        QCOMPARE(rig.notes(), rig.spoken);
        QCOMPARE(rig.windows.flight()->events().size(), std::size_t(3));
    }

    void replayGivesNoAlarms()
    {
        Rig rig;
        rig.fly(75, 60, true);
        QCOMPARE(rig.windows.flight()->state().phase, FlightPhase::Landed);
        QVERIFY(rig.spoken.isEmpty());
        QVERIFY(rig.notes().isEmpty());
        QCOMPARE(rig.windows.flight()->sampleAgeS(), -1.0);
    }

    void fastDescentAndDeployFailureAreCritical()
    {
        Rig rig;
        rig.fly(20, 60);   // sin paracaídas: 60 m/s
        QCOMPARE(rig.spoken.filter("Descenso muy rápido").size(), 1);   // una vez, no en cada muestra
        SensorData s = parsed(frame(50, 0, 200, 4), 21);
        rig.windows.flight()->onSample(s);
        rig.windows.flight()->onSample(parsed(frame(40, 0, 201, 4), 21.2));
        QCOMPARE(rig.spoken.filter("fallo de recuperación").size(), 1);
        QCOMPARE(rig.windows.notifications()->mostRelevant().level, Theme::Level::Crit);
    }

    // Volcarse subiendo rápido avisa; hacerlo en el apogeo, no.
    void tiltMattersOnlyWhileClimbingFast()
    {
        const auto fly = [](Rig& rig, double from, double to) {
            for (int i = 0; i <= 75; ++i) {
                const double t = i / 5.0;
                rig.windows.flight()->onSample(parsed(frame(heightAt(t, 10), 0, i, 1, 8.1, t >= from && t < to ? 20 : 90), t));
            }
        };
        Rig apogee;
        fly(apogee, 13, 15);
        QVERIFY(apogee.spoken.filter("Inclinación").isEmpty());
        Rig early;
        fly(early, 7, 9);
        QCOMPARE(early.spoken.filter("Inclinación").size(), 1);
    }

    void lowBatteryOnlyIfConfigured()
    {
        Rig rig({{"flight", QJsonObject{{"minBatteryV", 7.4}}}});
        for (int i = 0; i < 20; ++i)
            rig.windows.flight()->onSample(parsed(frame(0, 0, i, 1, i < 10 ? 8.0 : 7.2), i / 5.0));
        QCOMPARE(rig.spoken, QStringList{"Batería baja: 7,20 V"});
        Rig off;
        for (int i = 0; i < 20; ++i)
            off.windows.flight()->onSample(parsed(frame(0, 0, i, 1, 3.0), i / 5.0));
        QVERIFY(off.spoken.isEmpty());
    }

    // En vuelo, 1 s sin datos (configurado) y vuelta; en la rampa no molesta.
    void signalLossInFlight()
    {
        Rig rig({{"flight", QJsonObject{{"signalLostS", 1}}}});
        rig.fly(4);
        QTest::qWait(1700);
        QVERIFY(rig.spoken.isEmpty());
        rig.fly(10);
        rig.spoken.clear();
        QTRY_COMPARE_WITH_TIMEOUT(rig.spoken, QStringList{"Señal perdida en vuelo"}, 4000);
        QVERIFY(rig.windows.flight()->signalLost());
        rig.windows.flight()->onSample(parsed(frame(300, 0, 60), 12));
        QCOMPARE(rig.spoken.last(), QString("Señal recuperada"));
    }

    void packetLossIsCounted()
    {
        Rig rig;
        for (int p : {0, 1, 2, 5, 6, 10})
            rig.windows.flight()->onSample(parsed(frame(0, 0, p), p / 5.0));
        QCOMPARE(rig.windows.flight()->packets().lost, qint64(5));
        rig.windows.flight()->onSample(parsed(frame(0, 0, 0), 3));   // reinicio de la aviónica
        QCOMPARE(rig.windows.flight()->packets().lost, qint64(5));
        QVERIFY(std::fabs(rig.windows.flight()->packets().lossPercent() - 100.0 * 5 / 12) < 0.01);
    }

    // De la línea serie al archivo: eventos con su esquema y tramas con CRC malo aparte.
    void eventsReachTheSessionFolder()
    {
        Rig rig({{"commands", QJsonObject{{"enabled", true}}}, {"flight", QJsonObject{{"minBatteryV", 7.4}}}});
        QTRY_COMPARE(rig.manager.linkState(), int(SensorManager::Open));
        emit lastSerialReader()->partialLine("0.90,90,90,90,90,0.00,744.50,18.00,8.1,-80,1,0");   // trama empezada
        rig.manager.processRawData(frame(0) + "\n");
        QByteArray bad = frame(0);
        bad[3] = bad[3] == '6' ? '7' : '6';
        rig.manager.processRawData(bad + "\n");
        QTRY_VERIFY(rig.windows.flight()->hasSample());
        QVERIFY(rig.windows.sendAvionicsCommand(nullptr, "PING"));
        QTRY_COMPARE(serialWrites().size(), 1);
        const QByteArray reply = "#ACK,1,PING,OK";
        rig.manager.processRawData(reply + '*' + QByteArray::number(telemetryCrc16(reply), 16).toUpper().rightJustified(4, '0') + "\n");
        rig.windows.flight()->reset();
        rig.fly(20, 60);
        const QString dir = rig.manager.sessionDirectory();
        rig.manager.shutdown();
        const QList<QJsonObject> events = readJsonLines(dir + "/events.jsonl");
        QStringList phases;
        for (const QJsonObject& e : events)
            if (e.value("type") == "flight_phase")
                phases << e.value("phase").toString();
        QCOMPARE(phases, (QStringList{"liftoff", "apogee"}));
        QCOMPARE(std::count_if(events.begin(), events.end(), [](const QJsonObject& e) { return e.value("type") == "command"; }), 2);
        QCOMPARE(std::count_if(events.begin(), events.end(), [](const QJsonObject& e) { return e.value("alarm") == "fast_descent"; }), 1);
        QCOMPARE(readJsonObject(dir + "/manifest.json").value("counts").toObject().value("raw_status").toObject().value("crc_error").toInt(), 1);
        const QString keep = qEnvironmentVariable("BUHO_KEEP_SESSION");   // para validarla con tools/validate_session.py
        if (!keep.isEmpty()) {
            QDir().mkpath(keep);
            for (const QFileInfo& f : QDir(dir).entryInfoList(QDir::Files))
                QFile::copy(f.absoluteFilePath(), keep + "/" + f.fileName());
        }
    }

    // --- Alertas según la fase
    void alertsFollowThePhase()
    {
        const RangeChecker ranges;
        PhaseAlerts::Context c;
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::Pitch, 90, c), RangeChecker::Critical);   // sin fase: como siempre
        c.phase = FlightPhase::Pad;
        c.tiltDeg = 1;
        c.height = 0;
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::Pitch, 90, c), RangeChecker::OK);
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::Yaw, 118, c), RangeChecker::OK);
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::AltDiff, 2600, c), RangeChecker::OK);     // la referencia es la rampa
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::Pressure, 650, c), RangeChecker::Critical);
        c.phase = FlightPhase::Ascent;
        c.tiltDeg = 35;
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::Pitch, 55, c), RangeChecker::Warning);
        c.tiltDeg = 50;
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::Pitch, 40, c), RangeChecker::Critical);
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::AltDiff, 3000, c), RangeChecker::OK);
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::Satellites, 2, c), RangeChecker::Critical);  // el GPS sigue importando
        c.phase = FlightPhase::Descent;
        QCOMPARE(PhaseAlerts::check(ranges, SensorField::Pitch, -80, c), RangeChecker::OK);
    }

    // --- Lista previa
    void preflightList()
    {
        PreflightChecks::Inputs in;
        QVERIFY(!PreflightChecks::ready(PreflightChecks::run(in)));
        in.linkOpen = in.heightKnown = in.onPad = in.recording = true;
        in.sampleAgeS = 0.2;
        in.rateHz = 5;
        in.satellites = 10;
        in.hdop = 0.9;
        in.freeDiskGb = 50;
        const auto good = PreflightChecks::run(in);
        QVERIFY(PreflightChecks::ready(good));
        for (const auto& i : good)
            QCOMPARE(i.level, Theme::Level::Ok);
        const auto broken = [&](const std::function<void(PreflightChecks::Inputs&)>& f) {
            PreflightChecks::Inputs x = in;
            f(x);
            return !PreflightChecks::ready(PreflightChecks::run(x));
        };
        QVERIFY(broken([](auto& x) { x.linkOpen = false; }));
        QVERIFY(broken([](auto& x) { x.sampleAgeS = 5; }));
        QVERIFY(broken([](auto& x) { x.satellites = 3; }));
        QVERIFY(broken([](auto& x) { x.heightKnown = false; }));
        QVERIFY(broken([](auto& x) { x.onPad = false; }));
        QVERIFY(broken([](auto& x) { x.storageOk = false; }));
        QVERIFY(broken([](auto& x) { x.freeDiskGb = 0.5; }));
        QVERIFY(broken([](auto& x) { x.batteryV = 7; x.minBatteryV = 7.4; }));
        QVERIFY(broken([](auto& x) { x.replay = true; }));
        QVERIFY(!broken([](auto& x) { x.recording = false; }));   // avisa, no impide
        QVERIFY(!broken([](auto& x) { x.cameras = 4; }));
    }

    // --- Ventana
    void viewShowsOnlyWhatIsKnown()
    {
        Rig rig({{"flight", QJsonObject{{"checklist", "Radio probada| Zona despejada |"}}}});
        FlightView view(&rig.windows);
        view.setFreeDiskProbe([] { return 100.0; });
        view.show();
        view.refresh();
        QCOMPARE(view.phaseText(), QString("Sin datos de vuelo"));
        QCOMPARE(view.metric("Altura"), QString("—"));
        QCOMPARE(view.metric("Satélites"), QString("—"));
        QCOMPARE(view.readyText(), QString("✖ No listo"));
        QVERIFY(view.qrText().isEmpty());
        rig.fly(75);
        view.refresh();
        QCOMPARE(view.phaseText(), QString("En tierra"));
        QVERIFY2(view.metric("Altura máxima").startsWith("41"), qPrintable(view.metric("Altura máxima")));
        QCOMPARE(view.metric("Altura"), QString("0 m"));
        QCOMPARE(view.metric("Batería"), QString("8,10 V"));
        QCOMPARE(view.metric("Recuperación"), QString("Armado"));
        QCOMPARE(view.qrText(), QString("https://maps.google.com/?q=4.62860,-74.06460"));
        QCOMPARE(view.eventLines().size(), 3);
        QVERIFY(view.eventLines()[1].contains("Apogeo"));
        // «Reiniciar» lo deja como al principio.
        rig.windows.requestReset();
        QTRY_COMPARE(view.phaseText(), QString("Sin datos de vuelo"));
        QVERIFY(view.eventLines().isEmpty());
    }

    // En una pantalla corriente, todo a la vista: las 10 gráficas y el modo vuelo.
    void windowsFitWithoutScrolling()
    {
        Rig rig;
        rig.fly(10);
        Widget charts(&rig.windows);
        FlightView flight(&rig.windows);
        for (QWidget* w : {static_cast<QWidget*>(&charts), static_cast<QWidget*>(&flight)}) {
            w->resize(1280, 720);
            w->show();
            QTest::qWait(50);
            for (QScrollArea* area : w->findChildren<QScrollArea*>())
                QVERIFY2(area->verticalScrollBar()->maximum() == 0,
                         qPrintable(QString("%1: sobran %2 px").arg(w->windowTitle()).arg(area->verticalScrollBar()->maximum())));
        }
    }

    void readyOnlyWithTheManualChecks()
    {
        Rig rig({{"flight", QJsonObject{{"checklist", "Radio probada|Zona despejada"}}}});
        FlightView view(&rig.windows);
        view.setFreeDiskProbe([] { return 100.0; });
        QTRY_COMPARE(rig.manager.linkState(), int(SensorManager::Open));
        rig.fly(4);
        view.refresh();
        QCOMPARE(view.readyText(), QString("▲ Faltan 2 comprobaciones manuales"));
        for (QCheckBox* c : view.findChildren<QCheckBox*>())
            if (c->text() == "Radio probada" || c->text() == "Zona despejada")
                c->setChecked(true);
        QCOMPARE(view.readyText(), QString("✔ Listo"));
    }

    // ui.language=en: la interfaz, el informe y los avisos hablados, en inglés.
    void englishInterface()
    {
        const QLocale before;
        QVERIFY(UiLanguage::install(*qApp, "en", QStringLiteral(BUHO_ENGLISH_QM)));
        const auto restore = qScopeGuard([&] {
            for (QTranslator* t : qApp->findChildren<QTranslator*>())
                delete t;
            QLocale::setDefault(before);
        });
        Rig rig;
        FlightView view(&rig.windows);
        rig.fly(75);
        view.refresh();
        QCOMPARE(view.phaseText(), QString("Landed"));
        QCOMPARE(view.metric("Battery"), QString("8.10 V"));
        QCOMPARE(rig.spoken.first(), QString("Liftoff"));
        InicioWindow start(&rig.windows);
        QStringList options;
        for (QCheckBox* c : start.findChildren<QCheckBox*>())
            options << c->text();
        QVERIFY2(options.contains("Main 2D charts (Operation)"), qPrintable(options.join("|")));
        QVERIFY(!UiLanguage::install(*qApp, "en", "no-existe.qm"));   // sin traducción: se avisa y sale en español
    }

    void publicViewPaintsTheFlight()
    {
        Rig rig;
        rig.fly(10);
        PublicView view(rig.windows.flight());
        view.resize(640, 360);
        const QImage before = view.grab().toImage();
        rig.fly(75);
        QVERIFY(before != view.grab().toImage());
        for (const QSize& s : {QSize(320, 180), QSize(1920, 1080), QSize(500, 1000)}) {
            view.resize(s);
            QVERIFY(!view.grab().isNull());
        }
    }

    // --- Archivos de un vuelo
    void analysisMatchesTheFlight()
    {
        Workspace ws;
        const FlightAnalysis f = FlightFiles::analyze(writeFlight(ws.path("vuelo")));
        QVERIFY2(f.ok(), qPrintable(f.error));
        QCOMPARE(f.name, QString("vuelo"));
        QCOMPARE(f.operatorName, QString("Prueba"));
        QCOMPARE(f.samples, qint64(425));
        QVERIFY(f.flew());
        QCOMPARE(f.events.size(), std::size_t(3));
        QVERIFY(std::fabs(f.state.maxHeight - 412.8) < 1.5);
        QCOMPARE(f.packetsLost, qint64(4));
        QVERIFY(std::fabs(f.state.distance - 138) < 2);
        QVERIFY(std::fabs(f.points.first().t + 5) < 0.6);   // el despegue es t = 0
        QVERIFY(!FlightFiles::analyze(ws.path("no-existe.csv")).ok());
    }

    void kmlIsWellFormedAndComplete()
    {
        Workspace ws;
        const FlightAnalysis f = FlightFiles::analyze(writeFlight(ws.path("vuelo")));
        QString error;
        QVERIFY(FlightFiles::writeKml(f, ws.path("v.kml"), &error));
        QXmlStreamReader x(readAll(ws.path("v.kml")));
        QStringList names;
        int coordinates = 0;
        while (!x.atEnd()) {
            x.readNext();
            if (x.isStartElement() && x.name() == QLatin1String("name"))
                names << x.readElementText();
            else if (x.isStartElement() && x.name() == QLatin1String("coordinates")) {
                const QStringList first = x.readElementText().split(' ').first().split(',');
                QCOMPARE(first.size(), 3);
                QVERIFY(std::fabs(first[0].toDouble() - kPadLon) < 0.01);   // longitud primero
                QVERIFY(std::fabs(first[1].toDouble() - kPadLat) < 0.01);
                ++coordinates;
            }
        }
        QVERIFY2(!x.hasError(), qPrintable(x.errorString()));
        QCOMPARE(names.mid(1), (QStringList{"Trayectoria", "Despegue", "Apogeo", "Aterrizaje"}));
        QCOMPARE(coordinates, 4);
        FlightAnalysis blind = f;
        for (auto& p : blind.points)
            p.positionKnown = false;
        QVERIFY(!FlightFiles::writeKml(blind, ws.path("x.kml"), &error));
        QVERIFY(error.contains("GPS"));
        QVERIFY(!QFileInfo::exists(ws.path("x.kml")));
    }

    void pdfReport()
    {
        Rig rig;
        const QString samples = writeFlight(rig.ws.path("vuelo"));
        const QString out = qEnvironmentVariable("BUHO_KEEP_PDF", rig.ws.path("informe.pdf"));
        QVERIFY(FlightReport::exportFlight(&rig.windows, samples, out, true));
        const QByteArray pdf = readAll(out);
        QVERIFY(pdf.startsWith("%PDF-"));
        QVERIFY(pdf.size() > 5000);
        QCOMPARE(pdf.count("/Type /Page\n"), 2);
        QVERIFY(rig.windows.notifications()->all().last().text.startsWith("Guardado en"));
        QVERIFY(!FlightReport::exportFlight(&rig.windows, rig.ws.path("nada.csv"), rig.ws.path("n.pdf"), true));
        QVERIFY(!QFileInfo::exists(rig.ws.path("n.pdf")));
    }

    void openRocketAndComparison()
    {
        Rig rig;
        QByteArray or1 = "# Simulation 1 (Up to date)\n# Event LIFTOFF occurred at t=0.5 seconds\n"
                         "# Time (s),Altitude (ft),Vertical velocity (m/s)\n";
        for (int i = 0; i <= 100; ++i) {
            const double t = i / 5.0, h = std::max(0.0, 90 * t - 9.81 * t * t / 2);
            or1 += QByteArray::number(t) + ',' + QByteArray::number(h / 0.3048) + ',' + QByteArray::number(90 - 9.81 * t) + '\n';
        }
        QVERIFY(writeFile(rig.ws.path("sim.csv"), or1));
        const FlightAnalysis sim = FlightFiles::load(rig.ws.path("sim.csv"));
        QVERIFY2(sim.ok(), qPrintable(sim.error));
        QVERIFY(std::fabs(sim.state.maxHeight - 412.8) < 0.5);      // pies a metros
        QVERIFY(std::fabs(sim.points.first().t + 0.5) < 1e-9);      // alineada por el despegue
        QVERIFY(writeFile(rig.ws.path("raro.csv"), "# Time (s),Altitude (furlong)\n0,0\n"));
        QVERIFY(!FlightFiles::load(rig.ws.path("raro.csv")).ok());

        CompareView view(&rig.windows);
        QVERIFY(view.load(0, writeFlight(rig.ws.path("vuelo"))));
        QVERIFY(view.load(1, rig.ws.path("sim.csv")));
        QVERIFY(view.message().isEmpty());
        QVERIFY2(view.cell(0, 0).startsWith("41") && view.cell(0, 1).startsWith("412"), qPrintable(view.cell(0, 0)));
        QCOMPARE(view.cell(5, 1), QString("—"));    // la simulación no trae posición
        QVERIFY(!view.load(0, rig.ws.path("nada.csv")));
        QVERIFY(view.message().contains("No se pudo abrir"));
    }

    // --- Vista móvil
    void mobileViewNeedsItsKey()
    {
        MobileServer server;
        server.setStateProvider([] { return QJsonObject{{"phase", "Ascenso"}}; });
        server.setTexts({{"lang", "es"}, {"open", "</script><b>"}});
        QString error;
        QVERIFY2(server.start("127.0.0.1", 0, &error), qPrintable(error));
        QCOMPARE(server.key().size(), 32);
        const QByteArray key = server.key().toUtf8();
        const QByteArray page = httpGet(server.port(), "GET /?k=" + key + " HTTP/1.1\r\nHost: x\r\n\r\n");
        QVERIFY(page.startsWith("HTTP/1.1 200"));
        QVERIFY(page.contains("Content-Security-Policy"));
        QVERIFY(!page.contains("</script><b>"));     // los textos no pueden cerrar el guion
        const QByteArray state = httpGet(server.port(), "GET /state?k=" + key + " HTTP/1.1\r\n\r\n");
        QCOMPARE(QJsonDocument::fromJson(state.mid(state.indexOf("\r\n\r\n") + 4)).object().value("phase").toString(), QString("Ascenso"));
        QVERIFY(httpGet(server.port(), "GET / HTTP/1.1\r\n\r\n").startsWith("HTTP/1.1 403"));
        QVERIFY(httpGet(server.port(), "GET /state?k=" + QByteArray(32, '0') + " HTTP/1.1\r\n\r\n").startsWith("HTTP/1.1 403"));
        QVERIFY(httpGet(server.port(), "POST /state?k=" + key + " HTTP/1.1\r\n\r\n").startsWith("HTTP/1.1 405"));
        QVERIFY(httpGet(server.port(), "GET /../secreto?k=" + key + " HTTP/1.1\r\n\r\n").startsWith("HTTP/1.1 404"));
        QVERIFY(httpGet(server.port(), QByteArray(9000, 'a')).startsWith("HTTP/1.1 400"));
        const QString old = server.key();
        QVERIFY(server.start("127.0.0.1", 0, &error));
        QVERIFY(server.key() != old);
        server.stop();
        QVERIFY(!server.isRunning() && server.urls().isEmpty());
        QVERIFY(!server.start("no es ip", 0, &error));
        QCOMPARE(MobileServer::localAddresses({QHostAddress("127.0.0.1"), QHostAddress("169.254.1.1"), QHostAddress("8.8.8.8"),
                                               QHostAddress("192.168.1.20"), QHostAddress("::1")}),
                 (QStringList{"192.168.1.20", "8.8.8.8"}));
    }

    void mobileStateFromTheFlight()
    {
        Rig rig;
        QVERIFY(rig.windows.mobileState().value("position").isNull());
        rig.fly(10);
        const QJsonObject s = rig.windows.mobileState();
        QCOMPARE(s.value("phase").toString(), QString("Ascenso"));
        QCOMPARE(s.value("position").toObject().value("lat").toString(), QString("4.628600"));
        QVERIFY(s.value("linkOk").toBool());
    }

    // --- Órdenes
    void commandFormat()
    {
        const QByteArray line = CommandLink::encode(7, "PING");
        QVERIFY(line.startsWith("$XAE,7,PING*") && line.endsWith("\r\n"));
        QVERIFY(CommandLink::encode(1, "IGNITE").isEmpty());
        QVERIFY(CommandLink::encode(1, "PING\r\nX").isEmpty());
        const auto ack = [](const QByteArray& body) { return body + '*' + QByteArray::number(telemetryCrc16(body), 16).rightJustified(4, '0'); };
        const CommandLink::Reply r = CommandLink::parseReply(ack("#ACK,7,PING,OK"));
        QVERIFY(r.valid && r.ok && r.id == 7);
        QVERIFY(!CommandLink::parseReply("#ACK,7,PING,OK*0000").valid);
        QVERIFY(!CommandLink::parseReply(ack("#ACK,7,PING,QUIZAS")).valid);
    }

    void commandsAreOffByDefaultAndConfirmed()
    {
        Rig off;
        QVERIFY(!off.windows.sendAvionicsCommand(nullptr, "PING"));
        QVERIFY(serialWrites().isEmpty());
        Rig rig({{"commands", QJsonObject{{"enabled", true}}}});
        QSignalSpy results(&rig.manager, &SensorManager::commandResult);
        QVERIFY(rig.windows.sendAvionicsCommand(nullptr, "PING"));
        QTRY_COMPARE(serialWrites().size(), 1);
        QVERIFY(rig.confirmations.isEmpty());          // PING no cambia nada en el cohete
        const QByteArray reply = "#ACK,1,PING,OK";
        rig.manager.processRawData(reply + '*' + QByteArray::number(telemetryCrc16(reply), 16).rightJustified(4, '0') + "\n");
        QTRY_COMPARE(results.size(), 1);
        QCOMPARE(results[0][1].toString(), QString("ok"));
        rig.answer = false;
        QVERIFY(!rig.windows.sendAvionicsCommand(nullptr, "CAL_ACC"));   // «No» en la confirmación
        QCOMPARE(rig.confirmations.size(), 1);
        rig.answer = true;
        rig.fly(8);
        QVERIFY(!rig.windows.sendAvionicsCommand(nullptr, "CAL_ACC"));   // en vuelo, nunca
        QCOMPARE(serialWrites().size(), 1);
    }

    // El cohete despega con el diálogo de confirmación abierto: no se envía.
    void liftoffDuringTheConfirmationStopsTheCommand()
    {
        Rig rig({{"commands", QJsonObject{{"enabled", true}}}});
        rig.windows.setConfirmer([&](QWidget*, const QString&, const QString&) {
            rig.fly(8);
            return true;
        });
        QVERIFY(!rig.windows.sendAvionicsCommand(nullptr, "CAL_GYRO"));
        QTest::qWait(50);
        QVERIFY(serialWrites().isEmpty());
    }

    void commandWithoutAnswerTimesOut()
    {
        Rig rig({{"commands", QJsonObject{{"enabled", true}}}});
        QSignalSpy results(&rig.manager, &SensorManager::commandResult);
        QVERIFY(rig.windows.sendAvionicsCommand(nullptr, "PING"));
        QVERIFY(rig.windows.sendAvionicsCommand(nullptr, "CAL_ACC"));   // la anterior espera: se dice, no se calla
        QTRY_COMPARE(results.size(), 1);
        QCOMPARE(results.takeFirst(), (QVariantList{"CAL_ACC", "busy"}));
        QTRY_COMPARE_WITH_TIMEOUT(results.size(), 1, 5000);
        QCOMPARE(results[0][1].toString(), QString("timeout"));
    }

    // --- Cámaras
    void ffmpegArgumentsForEachUse()
    {
        const QStringList live = VideoManager::ffmpegArguments({});
        QVERIFY(live.contains("pipe:0") && live.last() == "pipe:1");
        QVERIFY(!live.contains("nobuffer"));   // tiraba el primer fotograma clave
        const QStringList play = VideoManager::ffmpegArguments({"b.ts", 12.5, 2.0, false});
        QVERIFY(!play.contains("pipe:0"));
        QCOMPARE(play[play.indexOf("-ss") + 1], QString("12.500"));
        QCOMPARE(play[play.indexOf("-readrate") + 1], QString("2.00"));
    }

    // La cámara se reinicia mientras se graba: su reloj vuelve a cero, y el resto va a
    // otro archivo con su propia hora de inicio.
    void cameraRestartSplitsTheRecording()
    {
        const auto packet = [](double clock) {
            QByteArray p(188, char(0xFF));
            const quint64 pcr = quint64(clock * 90000);
            const uchar head[] = {0x47, 0x01, 0x00, 0x30, 7, 0x10, uchar(pcr >> 25), uchar(pcr >> 17), uchar(pcr >> 9), uchar(pcr >> 1),
                                  uchar(pcr << 7), 0};
            return QByteArray(reinterpret_cast<const char*>(head), int(sizeof head)) + p.mid(int(sizeof head));
        };
        // El reloj se lee igual con los paquetes cortados de cualquier forma, y con un
        // 0x47 donde no empieza ninguno (ffmpeg sin pkt_size: 1472 bytes).
        QByteArray stream;
        for (int i = 0; i < 400; ++i) {
            QByteArray filler(188, '\x47');
            filler.replace(0, 4, QByteArray::fromHex("47010110"));   // PID con datos y sin PCR
            stream += i % 10 ? filler : packet(i / 100.0);
        }
        for (int cut : {188, 1316, 1472, 1000, 77}) {
            TsClock ts;
            double last = -1;
            int seen = 0;
            for (qsizetype i = 0; i < stream.size(); i += cut) {
                const double c = ts.feed(stream.mid(i, cut));
                if (c < 0)
                    continue;
                QVERIFY2(c > last && c < 4, qPrintable(QString("%1: %2 tras %3").arg(cut).arg(c).arg(last)));
                last = c;
                ++seen;
            }
            QVERIFY(ts.isTransportStream() && seen == 40);
        }
        TsClock other;
        QCOMPARE(other.feed(QByteArray(3000, 'x')), -1.0);
        QVERIFY(!other.isTransportStream());
        const QString ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (ffmpeg.isEmpty())
            QSKIP("ffmpeg no está instalado");
        Workspace ws;
        QVERIFY(QDir().mkpath(ws.path("rec")));
        QUdpSocket probe;
        QVERIFY(probe.bind(QHostAddress::LocalHost, 0));
        const quint16 port = probe.localPort();
        probe.close();
        VideoSubsystem video;
        video.setFfmpegPath(ffmpeg);
        video.start(1, port);
        video.startRecording(ws.path("rec/rec_B.csv"));
        QUdpSocket camera;
        const auto count = [&] { return QDir(ws.path("rec")).entryList({"rec_B_cam1*.ts"}).size(); };
        double clock = 50;
        const auto send = [&] {
            clock += 0.02;
            camera.writeDatagram(packet(clock) + packet(clock) + packet(clock), QHostAddress::LocalHost, port);
            QTest::qWait(20);
        };
        for (int i = 0; i < 300 && count() == 0; ++i) send();
        for (int i = 0; i < 25; ++i) send();
        QCOMPARE(count(), 1);
        clock = 0;
        for (int i = 0; i < 100 && count() == 1; ++i) send();
        QCOMPARE(count(), 2);
        for (int i = 0; i < 25; ++i) send();
        QCOMPARE(count(), 2);
        video.stopRecording();
        video.stopAll();
    }

    // La orden de cámara documentada, sin pkt_size: un solo archivo.
    void unalignedCameraIsRecordedInOneFile()
    {
        const QString ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (ffmpeg.isEmpty())
            QSKIP("Necesita ffmpeg en el PATH");
        Workspace ws;
        QVERIFY(QDir().mkpath(ws.path("rec")));
        const quint16 port = freeUdpPort();
        VideoSubsystem video;
        video.setFfmpegPath(ffmpeg);
        video.start(1, port);
        QProcess camera;
        camera.start(ffmpeg, {"-hide_banner", "-loglevel", "error", "-re", "-f", "lavfi", "-i", "testsrc2=size=640x360:rate=30,noise=alls=60:allf=t",
                              "-c:v", "mpeg2video", "-g", "30", "-b:v", "4M", "-f", "mpegts", QString("udp://127.0.0.1:%1").arg(port)});
        if (!camera.waitForStarted(5000))
            QSKIP("ffmpeg no arranca");
        video.startRecording(ws.path("rec/rec_U.csv"));
        const auto files = [&] { return QDir(ws.path("rec")).entryList({"rec_U_cam1*.ts"}); };
        QTRY_COMPARE_WITH_TIMEOUT(files().size(), 1, 15000);
        QTest::qWait(8000);
        QCOMPARE(files().size(), 1);
        video.stopRecording();
        video.stopAll();
        camera.kill();
        camera.waitForFinished();
        QVERIFY(QFileInfo(ws.path("rec/rec_U_cam1.ts")).size() > 2000000);
    }

    // Con ffmpeg de verdad (si está instalado): se graba lo que llega por UDP y se
    // reproduce después sincronizado con la hora de los datos.
    void camerasAreRecordedAndReplayed()
    {
        const QString ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (ffmpeg.isEmpty())
            QSKIP("Necesita ffmpeg en el PATH");
        Workspace ws;
        const quint16 port = freeUdpPort();
        VideoSubsystem video;
        video.setFfmpegPath(ffmpeg);
        QSignalSpy frames(&video, &VideoSubsystem::frameReady);
        video.start(1, port);
        QProcess camera;
        camera.start(ffmpeg, {"-hide_banner", "-loglevel", "error", "-re", "-f", "lavfi", "-i", "testsrc2=size=320x180:rate=30",
                              "-c:v", "mpeg2video", "-g", "15", "-f", "mpegts", QString("udp://127.0.0.1:%1?pkt_size=1316").arg(port)});
        if (!camera.waitForStarted(5000))
            QSKIP("ffmpeg no arranca");
        QTRY_VERIFY_WITH_TIMEOUT(frames.size() > 5, 20000);
        QCOMPARE(video.connectedCount(), 1);
        QDir().mkpath(ws.path("rec"));
        // Empezar y parar de grabar no corta la imagen (antes, unos 5 s).
        QElapsedTimer gap;
        qint64 worst = 0;
        gap.start();
        const auto watch = connect(&video, &VideoSubsystem::frameReady, &video, [&] { worst = std::max(worst, gap.restart()); });
        const qint64 pressed = QDateTime::currentMSecsSinceEpoch();
        video.startRecording(ws.path("rec/rec_A.csv"));
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(ws.path("rec/rec_A_video.json")), 15000);
        QTest::qWait(3000);
        const double recordedS = double(QDateTime::currentMSecsSinceEpoch() - pressed) / 1000.0;
        video.stopRecording();
        QTest::qWait(1000);
        disconnect(watch);
        QVERIFY2(worst < 700, qPrintable(QString("%1 ms sin imagen").arg(worst)));
        camera.kill();
        camera.waitForFinished();
        const QJsonObject index = readJsonObject(ws.path("rec/rec_A_video.json"));
        const QJsonObject first = index.value("videos").toArray().first().toObject();
        QCOMPARE(first.value("camera").toInt(), 1);
        QCOMPARE(first.value("file").toString(), QString("rec_A_cam1.ts"));
        QVERIFY(QFileInfo(ws.path("rec/rec_A_cam1.ts")).size() > 20000);
        QVERIFY(qAbs(qint64(first.value("start_utc_ms").toDouble()) - pressed) < 500);
        // El archivo dura lo que se grabó: su hora de inicio vale para sincronizarlo.
        QProcess probe;
        probe.start(ffmpeg, {"-hide_banner", "-i", ws.path("rec/rec_A_cam1.ts")});
        probe.waitForFinished();
        const QRegularExpressionMatch m = QRegularExpression("Duration: 00:00:(\\d+\\.\\d+)").match(probe.readAllStandardError());
        QVERIFY(m.hasMatch());
        QVERIFY2(std::fabs(m.captured(1).toDouble() - recordedS) < 1.0, qPrintable(QString("%1 de %2 s").arg(m.captured(1)).arg(recordedS)));

        QTest::qWait(3500);   // la cámara se da por perdida
        frames.clear();
        video.loadRecordedVideo(ws.path("rec"));
        const qint64 start = qint64(first.value("start_utc_ms").toDouble());
        QCOMPARE(video.syncPlayback(start - 60000, 1.0, false), 0);   // antes de que hubiera video
        QCOMPARE(video.syncPlayback(start + 500, 1.0, false), 1);
        QTRY_VERIFY_WITH_TIMEOUT(frames.size() > 20, 15000);
        QCOMPARE(video.connectedCount(), 0);                         // un archivo no es una cámara conectada
        video.syncPlayback(start + 1500, 1.0, true);
        QTest::qWait(700);
        const int paused = frames.size();
        QTest::qWait(700);
        QVERIFY(frames.size() - paused <= 1);
        video.stopPlayback();
        video.stopAll();
    }
};

QTEST_MAIN(TestFlightApp)
#include "tst_flight_app.moc"
