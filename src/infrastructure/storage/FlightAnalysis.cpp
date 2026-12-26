#include "infrastructure/storage/FlightAnalysis.h"

#include "core/telemetry/PacketCounter.h"
#include "infrastructure/storage/SessionTools.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimeZone>
#include <QXmlStreamWriter>

#include <algorithm>
#include <cmath>

namespace {

QString text(const char* source)
{
    return QCoreApplication::translate("FlightFiles", source);
}

void countMask(QMap<QString, int>& counts, uint32_t mask)
{
    for (int i = 0; mask && i < int(SensorField::Count); ++i)
        if (mask & fieldBit(SensorField(i)))
            ++counts[QLatin1String(SensorData::fieldName(SensorField(i)))];
}

// Factor a unidades SI, o 0 si no se reconoce.
double unitFactor(const QString& unit)
{
    static const QMap<QString, double> factors = {
        {"s", 1.0}, {"ms", 0.001}, {"min", 60.0}, {"m", 1.0}, {"ft", 0.3048}, {"km", 1000.0}, {"mi", 1609.344},
        {"m/s", 1.0}, {"ft/s", 0.3048}, {"km/h", 1.0 / 3.6}, {"mph", 0.44704}};
    return factors.value(unit.trimmed().toLower(), 0.0);
}

QString coordinate(const GeoMath::Point& p, double height)
{
    return QStringLiteral("%1,%2,%3").arg(p.longitude, 0, 'f', 7).arg(p.latitude, 0, 'f', 7)
        .arg(std::isfinite(height) ? std::max(0.0, height) : 0.0, 0, 'f', 1);
}

bool looksLikeOpenRocket(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    for (int i = 0; i < 40 && !f.atEnd(); ++i) {
        const QString line = QString::fromUtf8(f.readLine(4096));
        if (line.startsWith('#') && line.contains("Time (") && line.contains("Altitude ("))
            return true;
    }
    return false;
}

} // namespace

namespace FlightFiles {

FlightAnalysis analyze(const QString& path, const FlightRules& rules)
{
    FlightAnalysis out;
    out.path = path;
    const QFileInfo info(path);
    const bool session = info.fileName() == QLatin1String("samples.csv");
    out.name = session ? info.absoluteDir().dirName() : info.completeBaseName();
    if (session) {
        const QJsonObject manifest = SessionTools::readManifest(info.absolutePath());
        out.sessionId = manifest.value(QStringLiteral("session_id")).toString();
        out.operatorName = manifest.value(QStringLiteral("operator")).toString();
    }
    TelemetryCsv::Reader reader;
    if (!reader.open(path)) {
        out.error = reader.error();
        return out;
    }
    FlightTracker tracker(rules);
    SensorData s;
    double first = 0.0, last = 0.0, clock = 0.0;
    PacketCounter packets;
    while (reader.next(s)) {
        // Los formatos anteriores no traen hora de recepción: 5 Hz, como la reproducción.
        clock = s.rxUtcMs != 0 ? double(s.rxMonoNs) / 1e9 : (out.samples ? clock + 0.2 : 0.0);
        s.rxMonoNs = int64_t(clock * 1e9);
        if (out.samples == 0) {
            first = clock;
            if (s.rxUtcMs != 0)
                out.startUtc = QDateTime::fromMSecsSinceEpoch(s.rxUtcMs, QTimeZone::UTC);
        }
        last = clock;
        ++out.samples;
        countMask(out.invalid, s.invalidMask);
        countMask(out.suspect, s.suspectMask);
        packets.add(s.link.packet, clock);
        out.assumedRate = out.assumedRate || s.rxUtcMs == 0;
        if (std::isfinite(s.link.batteryV) && !(s.link.batteryV >= out.minBatteryV))
            out.minBatteryV = s.link.batteryV;
        if (std::isfinite(s.link.rssiDbm) && !(s.link.rssiDbm >= out.minRssiDbm))
            out.minRssiDbm = s.link.rssiDbm;
        tracker.update(s);
        const FlightState& st = tracker.state();
        FlightAnalysis::Point p;
        p.t = clock;
        // AltDiff crudo; se pasa a altura sobre la rampa al final, con su referencia definitiva.
        p.height = s.numeric(SensorField::AltDiff);
        p.verticalSpeed = std::isfinite(p.height) ? st.verticalSpeed : FlightState::kNaN;
        p.pressure = s.numeric(SensorField::Pressure);
        p.temperature = s.numeric(SensorField::Temperature);
        p.pitch = s.numeric(SensorField::Pitch);
        p.roll = s.numeric(SensorField::Roll);
        p.positionKnown = st.positionKnown && st.positionS == st.nowS;   // de esta muestra
        p.position = st.position;
        out.points.push_back(p);
    }
    out.skippedRows = reader.skippedLines();
    if (!reader.error().isEmpty() || out.samples == 0) {
        out.error = reader.error().isEmpty() ? text("El archivo no contiene filas de datos legibles") : reader.error();
        return out;
    }
    out.packetsLost = packets.received ? packets.lost : -1;
    out.state = tracker.state();
    out.events = tracker.events();
    out.durationS = last - first;
    const double zero = out.zeroS = out.flew() ? out.state.liftoffS : first;
    const double pad = std::isfinite(out.state.padAltitude) ? out.state.padAltitude : 0.0;
    for (FlightAnalysis::Point& p : out.points) {
        p.t -= zero;
        p.height -= pad;
    }
    return out;
}

bool writeKml(const FlightAnalysis& f, const QString& outFile, QString* error)
{
    QVector<const FlightAnalysis::Point*> track;
    for (const FlightAnalysis::Point& p : f.points)
        if (p.positionKnown)
            track.push_back(&p);
    if (track.isEmpty()) {
        if (error) *error = text("El archivo no tiene posiciones GPS válidas");
        return false;
    }
    QSaveFile file(outFile);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    QXmlStreamWriter x(&file);
    x.setAutoFormatting(true);
    x.setAutoFormattingIndent(1);
    x.writeStartDocument();
    x.writeStartElement(QStringLiteral("kml"));
    x.writeDefaultNamespace(QStringLiteral("http://www.opengis.net/kml/2.2"));
    x.writeStartElement(QStringLiteral("Document"));
    x.writeTextElement(QStringLiteral("name"), QStringLiteral("XAE_003 · ") + f.name);
    const auto style = [&x](const char* id, const char* line, const char* poly) {
        x.writeStartElement(QStringLiteral("Style"));
        x.writeAttribute(QStringLiteral("id"), QLatin1String(id));
        x.writeStartElement(QStringLiteral("LineStyle"));
        x.writeTextElement(QStringLiteral("color"), QLatin1String(line));
        x.writeTextElement(QStringLiteral("width"), QStringLiteral("3"));
        x.writeEndElement();
        x.writeStartElement(QStringLiteral("PolyStyle"));
        x.writeTextElement(QStringLiteral("color"), QLatin1String(poly));
        x.writeEndElement();
        x.writeEndElement();
    };
    style("track", "ff00a5ff", "4000a5ff");   // aabbggrr: naranja

    x.writeStartElement(QStringLiteral("Placemark"));
    x.writeTextElement(QStringLiteral("name"), text("Trayectoria"));
    x.writeTextElement(QStringLiteral("styleUrl"), QStringLiteral("#track"));
    x.writeStartElement(QStringLiteral("LineString"));
    x.writeTextElement(QStringLiteral("extrude"), QStringLiteral("1"));
    x.writeTextElement(QStringLiteral("altitudeMode"), QStringLiteral("relativeToGround"));
    // Google Earth se vuelve lento con cientos de miles de puntos: como mucho 20 000.
    const int step = int((track.size() + 19999) / 20000);
    QString line;
    for (int i = 0; i < track.size(); i += step)
        line += coordinate(track[i]->position, track[i]->height) + QLatin1Char(' ');
    if ((track.size() - 1) % step != 0)
        line += coordinate(track.last()->position, track.last()->height);
    x.writeTextElement(QStringLiteral("coordinates"), line.trimmed());
    x.writeEndElement();
    x.writeEndElement();

    const auto pin = [&x](const QString& name, const QString& description, const GeoMath::Point& p, double height) {
        x.writeStartElement(QStringLiteral("Placemark"));
        x.writeTextElement(QStringLiteral("name"), name);
        x.writeTextElement(QStringLiteral("description"), description);
        x.writeStartElement(QStringLiteral("Point"));
        x.writeTextElement(QStringLiteral("altitudeMode"), QStringLiteral("relativeToGround"));
        x.writeTextElement(QStringLiteral("coordinates"), coordinate(p, height));
        x.writeEndElement();
        x.writeEndElement();
    };
    for (const FlightEvent& e : f.events) {
        if (!e.positionKnown)
            continue;
        const QString name = e.type == FlightEvent::Type::Liftoff ? text("Despegue")
                             : e.type == FlightEvent::Type::Apogee ? text("Apogeo") : text("Aterrizaje");
        QStringList detail;
        if (std::isfinite(e.tPlusS))
            detail << QStringLiteral("T+ %1 s").arg(e.tPlusS, 0, 'f', 1);
        double height = e.height;
        if (std::isfinite(height)) {
            detail << QStringLiteral("%1 m").arg(height, 0, 'f', 1);
        } else {   // sin rampa no hay altura sobre ella: el punto va donde lo dibuja la trayectoria
            const auto drawn = std::min_element(f.points.cbegin(), f.points.cend(), [&](const auto& a, const auto& b) {
                return std::fabs(a.t + f.zeroS - e.atS) < std::fabs(b.t + f.zeroS - e.atS);
            });
            height = drawn == f.points.cend() ? 0.0 : drawn->height;
        }
        pin(name, detail.join(QStringLiteral(" · ")), e.position, height);
    }
    if (f.state.phase != FlightPhase::Landed)
        pin(text("Última posición"), QStringLiteral("%1, %2").arg(track.last()->position.latitude, 0, 'f', 7)
                                         .arg(track.last()->position.longitude, 0, 'f', 7),
            track.last()->position, track.last()->height);
    x.writeEndElement();
    x.writeEndElement();
    x.writeEndDocument();
    if (x.hasError() || !file.commit()) {
        if (error) *error = file.errorString();
        return false;
    }
    return true;
}

FlightAnalysis readOpenRocket(const QString& path)
{
    FlightAnalysis out;
    out.path = path;
    out.name = QFileInfo(path).completeBaseName();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        out.error = f.errorString();
        return out;
    }
    static const QRegularExpression column(QStringLiteral("([^,;\\t()#]+?)\\s*\\(([^)]*)\\)"));
    int timeColumn = -1, altitudeColumn = -1, speedColumn = -1;
    double timeUnit = 1, altitudeUnit = 1, speedUnit = 1;
    QChar separator;
    double liftoff = 0.0;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine(1 << 16)).trimmed();
        if (line.startsWith('#')) {
            if (timeColumn < 0 && line.contains("Time (")) {
                int i = 0;
                for (auto it = column.globalMatch(line); it.hasNext(); ++i) {
                    const auto m = it.next();
                    const QString name = m.captured(1).trimmed();
                    const double unit = unitFactor(m.captured(2));
                    if (name == "Time") { timeColumn = i; timeUnit = unit; }
                    else if (name == "Altitude") { altitudeColumn = i; altitudeUnit = unit; }
                    else if (name == "Vertical velocity") { speedColumn = i; speedUnit = unit; }
                }
            }
            static const QRegularExpression event(QStringLiteral("Event LIFTOFF occurred at t=([0-9.eE+-]+)"));
            const auto m = event.match(line);
            if (m.hasMatch())
                liftoff = m.captured(1).toDouble();
            continue;
        }
        if (line.isEmpty() || timeColumn < 0 || altitudeColumn < 0)
            continue;
        if (separator.isNull())
            separator = line.contains(';') ? ';' : line.contains('\t') ? '\t' : line.contains(',') ? ',' : ' ';
        const QStringList v = line.split(separator, separator == ' ' ? Qt::SkipEmptyParts : Qt::KeepEmptyParts);
        bool okT = false, okH = false;
        const double t = v.value(timeColumn).trimmed().toDouble(&okT) * timeUnit;
        const double h = v.value(altitudeColumn).trimmed().toDouble(&okH) * altitudeUnit;
        if (!okT || !okH || !std::isfinite(t) || !std::isfinite(h)) {
            ++out.skippedRows;
            continue;
        }
        FlightAnalysis::Point p;
        p.t = t;
        p.height = h;
        if (speedColumn >= 0) {
            bool ok = false;
            const double speed = v.value(speedColumn).trimmed().toDouble(&ok) * speedUnit;
            if (ok && std::isfinite(speed))
                p.verticalSpeed = speed;
        }
        out.points.push_back(p);
    }
    if (timeColumn < 0 || altitudeColumn < 0) {
        out.error = text("No es una exportación de OpenRocket: faltan las columnas «Time» y «Altitude»");
        return out;
    }
    if (timeUnit <= 0 || altitudeUnit <= 0 || (speedColumn >= 0 && speedUnit <= 0)) {
        out.error = text("Unidades no admitidas en el encabezado de OpenRocket");
        return out;
    }
    if (out.points.isEmpty()) {
        out.error = text("El archivo no contiene filas de datos legibles");
        return out;
    }
    out.samples = out.points.size();
    out.state.phase = FlightPhase::Landed;
    out.state.liftoffS = 0.0;
    out.state.maxHeight = out.points.first().height;
    double apogee = 0.0;
    for (FlightAnalysis::Point& p : out.points) {
        p.t -= liftoff;
        if (p.height > out.state.maxHeight) {
            out.state.maxHeight = p.height;
            apogee = p.t;
        }
        if (std::isfinite(p.verticalSpeed)) {
            if (!(p.verticalSpeed <= out.state.maxVerticalSpeed)) out.state.maxVerticalSpeed = p.verticalSpeed;
            if (!(-p.verticalSpeed <= out.state.maxDescentSpeed)) out.state.maxDescentSpeed = -p.verticalSpeed;
        }
    }
    FlightEvent e;
    e.type = FlightEvent::Type::Apogee;
    e.atS = e.tPlusS = apogee;
    e.height = out.state.maxHeight;
    out.events.push_back(e);
    out.durationS = out.points.last().t - out.points.first().t;
    return out;
}

FlightAnalysis load(const QString& path, const FlightRules& rules)
{
    return looksLikeOpenRocket(path) ? readOpenRocket(path) : analyze(path, rules);
}

} // namespace FlightFiles
