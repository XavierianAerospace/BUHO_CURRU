#include "FlightReport.h"

#include "FlightMonitor.h"
#include "WindowManager.h"
#include "infrastructure/storage/SessionTools.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPdfWriter>
#include <QPixmap>

#include <algorithm>
#include <cmath>
#include <functional>

namespace {

using Point = FlightAnalysis::Point;
using Getter = std::function<double(const Point&)>;

const QColor kInk(0x1F, 0x23, 0x28), kMuted(0x59, 0x63, 0x6E), kLine(0xD1, 0xD9, 0xE0), kAccent(0x0B, 0x5C, 0xAD);

QString num(double v, int decimals, const QString& unit)
{
    return std::isfinite(v) ? QLocale().toString(v, 'f', decimals) + unit : QStringLiteral("—");
}

// Paso «redondo» (1, 2 o 5 × 10^n) para unas `count` divisiones.
double niceStep(double span, int count)
{
    const double raw = span / std::max(1, count);
    const double power = std::pow(10.0, std::floor(std::log10(raw)));
    for (double k : {1.0, 2.0, 5.0, 10.0})
        if (raw <= k * power)
            return k * power;
    return 10 * power;
}

QFont font(double pt, bool bold = false)
{
    QFont f(QStringLiteral("Segoe UI"));
    f.setPointSizeF(pt);
    f.setBold(bold);
    return f;
}

// Una gráfica con su eje, dibujada por columnas (mínimo y máximo de cada una):
// los picos se ven aunque haya cientos de miles de muestras.
void chart(QPainter& p, const QRectF& area, const FlightAnalysis& f, const QString& title, const QString& xTitle, const Getter& get)
{
    p.setFont(font(9, true));
    p.setPen(kInk);
    p.drawText(QRectF(area.left(), area.top(), area.width(), 40), Qt::AlignLeft | Qt::AlignTop, title);
    const QRectF plot = area.adjusted(150, 55, -10, -75);
    double lo = INFINITY, hi = -INFINITY, t0 = INFINITY, t1 = -INFINITY;
    const auto [from, to] = f.window();
    for (const Point& s : f.points) {
        const double v = get(s);
        if (!std::isfinite(v) || s.t < from || s.t > to)
            continue;
        lo = std::min(lo, v); hi = std::max(hi, v);
        t0 = std::min(t0, s.t); t1 = std::max(t1, s.t);
    }
    p.setPen(QPen(kLine, 2));
    p.drawRect(plot);
    p.setFont(font(7.5));
    if (!(hi >= lo)) {
        p.setPen(kMuted);
        p.drawText(plot, Qt::AlignCenter, QCoreApplication::translate("FlightReport", "Sin datos en el archivo"));
        return;
    }
    if (hi - lo < 1e-9) { hi += 1; lo -= 1; }
    if (t1 - t0 < 1e-9) t1 = t0 + 1;
    const double pad = (hi - lo) * 0.05;
    lo -= pad; hi += pad;
    const auto x = [&](double t) { return plot.left() + (t - t0) / (t1 - t0) * plot.width(); };
    const auto y = [&](double v) { return plot.bottom() - (v - lo) / (hi - lo) * plot.height(); };
    const double stepY = niceStep(hi - lo, 4), stepX = niceStep(t1 - t0, 8);
    for (double v = std::ceil(lo / stepY) * stepY; v <= hi; v += stepY) {
        p.setPen(QPen(kLine, 1));
        p.drawLine(QPointF(plot.left(), y(v)), QPointF(plot.right(), y(v)));
        p.setPen(kMuted);
        p.drawText(QRectF(area.left(), y(v) - 20, 140, 40), Qt::AlignRight | Qt::AlignVCenter,
                   QLocale().toString(v + 0.0, 'f', stepY < 1 ? 1 : 0));
    }
    for (double t = std::ceil(t0 / stepX) * stepX; t <= t1; t += stepX) {
        p.setPen(QPen(kLine, 1));
        p.drawLine(QPointF(x(t), plot.top()), QPointF(x(t), plot.bottom()));
        p.setPen(kMuted);
        p.drawText(QRectF(x(t) - 80, plot.bottom() + 4, 160, 34), Qt::AlignCenter, QLocale().toString(t + 0.0, 'f', 0));
    }
    p.drawText(QRectF(plot.left(), plot.bottom() + 36, plot.width(), 36), Qt::AlignCenter, xTitle);

    p.save();
    p.setClipRect(plot);
    p.setPen(QPen(kMuted, 2, Qt::DashLine));
    for (const FlightEvent& e : f.events)
        p.drawLine(QPointF(x(e.atS - f.zeroS), plot.top()), QPointF(x(e.atS - f.zeroS), plot.bottom()));
    QPainterPath path;
    const int columns = int(plot.width() / 2);
    int column = -1;
    double cLo = 0, cHi = 0, previousT = NAN;
    bool open = false;
    const auto flush = [&] {
        if (column < 0)
            return;
        const double cx = plot.left() + (column + 0.5) * plot.width() / columns;
        if (open) path.lineTo(cx, y(cHi)); else path.moveTo(cx, y(cHi));
        path.lineTo(cx, y(cLo));
        open = true;
    };
    for (const Point& s : f.points) {
        const double v = get(s);
        if (!std::isfinite(v) || s.t < from || s.t > to)
            continue;
        const int c = std::min(columns - 1, int((s.t - t0) / (t1 - t0) * columns));
        if (c != column) {
            flush();
            column = c;
            cLo = cHi = v;
            if (std::isfinite(previousT) && s.t - previousT > 5)
                open = false;   // un corte de señal se ve como un hueco
        }
        cLo = std::min(cLo, v);
        cHi = std::max(cHi, v);
        previousT = s.t;
    }
    flush();
    p.setPen(QPen(kAccent, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    p.restore();
}

// Recorrido visto desde arriba, en metros desde la rampa y con la misma escala.
void groundTrack(QPainter& p, const QRectF& area, const FlightAnalysis& f, const QString& title)
{
    p.setFont(font(9, true));
    p.setPen(kInk);
    p.drawText(QRectF(area.left(), area.top(), area.width(), 40), Qt::AlignLeft | Qt::AlignTop, title);
    const QRectF plot = area.adjusted(0, 55, 0, -10);
    p.setPen(QPen(kLine, 2));
    p.setBrush(Qt::NoBrush);
    p.drawRect(plot);
    QVector<QPointF> track;
    double reach = 20;
    for (const Point& s : f.points) {
        if (!s.positionKnown || !f.state.padKnown)
            continue;
        const double d = GeoMath::distanceM(f.state.pad, s.position);
        const double b = GeoMath::bearingDeg(f.state.pad, s.position) * 3.14159265358979 / 180.0;
        track.push_back({d * std::sin(b), d * std::cos(b)});
        reach = std::max({reach, std::fabs(track.last().x()), std::fabs(track.last().y())});
    }
    p.setFont(font(7.5));
    if (track.isEmpty()) {
        p.setPen(kMuted);
        p.drawText(plot, Qt::AlignCenter, QCoreApplication::translate("FlightReport", "Sin datos en el archivo"));
        return;
    }
    const double k = std::min(plot.width(), plot.height()) / 2 / (reach * 1.12);
    const QPointF c = plot.center();
    const double ring = niceStep(reach, 2);
    p.save();
    p.setClipRect(plot);
    for (double r = ring; r * k < plot.width(); r += ring) {
        p.setPen(QPen(kLine, 2));
        p.drawEllipse(c, r * k, r * k);
        p.setPen(kMuted);
        p.drawText(QRectF(c.x() - 100, c.y() - r * k - 32, 200, 30), Qt::AlignCenter, FlightMonitor::metres(r));
    }
    QPainterPath path;
    for (int i = 0; i < track.size(); ++i) {
        const QPointF q(c.x() + track[i].x() * k, c.y() - track[i].y() * k);
        if (i) path.lineTo(q); else path.moveTo(q);
    }
    p.setPen(QPen(kAccent, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(path);
    p.setBrush(kInk);
    p.setPen(Qt::NoPen);
    p.drawEllipse(c, 8, 8);
    p.setBrush(QColor(0xC9, 0x3C, 0x37));
    p.drawEllipse(QPointF(c.x() + track.last().x() * k, c.y() - track.last().y() * k), 11, 11);
    p.restore();
    p.setPen(kMuted);
    p.drawText(plot.adjusted(10, 6, -10, -6), Qt::AlignTop | Qt::AlignRight, QCoreApplication::translate("FlightReport", "N ↑"));
    p.drawText(plot.adjusted(10, 6, -10, -6), Qt::AlignBottom | Qt::AlignLeft,
               QCoreApplication::translate("FlightReport", "Negro: rampa · Rojo: última posición"));
}

} // namespace

bool FlightReport::writePdf(const FlightAnalysis& f, const QString& outFile, QString* error)
{
    if (!f.ok()) {
        if (error) *error = f.error;
        return false;
    }
    QPdfWriter pdf(outFile);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(15, 14, 15, 14), QPageLayout::Millimeter);
    pdf.setResolution(254);   // 10 unidades por milímetro
    pdf.setTitle(tr("Informe de vuelo %1").arg(f.name));
    pdf.setCreator(QStringLiteral("XAE_003_Telemetry ") + QCoreApplication::applicationVersion());
    QPainter p;
    if (!p.begin(&pdf)) {
        if (error) *error = tr("No se pudo escribir %1").arg(QDir::toNativeSeparators(outFile));
        return false;
    }
    p.setRenderHint(QPainter::Antialiasing);
    const double W = pdf.width(), H = pdf.height();
    const auto footer = [&](int page) {
        p.setFont(font(7.5));
        p.setPen(kMuted);
        p.drawText(QRectF(0, H - 36, W, 36), Qt::AlignLeft | Qt::AlignBottom,
                   QStringLiteral("XAE_003_Telemetry %1 · Semillero XavierianAerospace (XAE)").arg(QCoreApplication::applicationVersion()));
        p.drawText(QRectF(0, H - 36, W, 36), Qt::AlignRight | Qt::AlignBottom, QString::number(page));
    };

    // --- Página 1: resumen
    const QPixmap logo(QStringLiteral(":/assets/logo_xae.png"));
    if (!logo.isNull())
        p.drawPixmap(QRectF(W - 200, 0, 200, 200), logo, logo.rect());
    p.setPen(kInk);
    p.setFont(font(18, true));
    p.drawText(QRectF(0, 0, W - 220, 90), Qt::AlignLeft | Qt::AlignVCenter, tr("Informe de vuelo"));
    p.setFont(font(10));
    p.setPen(kMuted);
    QStringList head{f.name};
    if (f.startUtc.isValid())
        head << tr("%1 (hora local)").arg(QLocale().toString(f.startUtc.toLocalTime(), QStringLiteral("d MMM yyyy, HH:mm:ss")));
    if (!f.operatorName.isEmpty())
        head << tr("Operador: %1").arg(f.operatorName);
    p.drawText(QRectF(0, 90, W - 220, 150), Qt::AlignLeft | Qt::AlignTop, head.join('\n'));

    double yy = 265;
    const auto table = [&](const QString& title, const QVector<QPair<QString, QString>>& rows, double x, double w, double from) {
        double y = from;
        p.setFont(font(11, true));
        p.setPen(kInk);
        p.drawText(QRectF(x, y, w, 50), Qt::AlignLeft | Qt::AlignVCenter, title);
        y += 58;
        for (const auto& [name, value] : rows) {
            p.setPen(QPen(kLine, 1));
            p.drawLine(QPointF(x, y), QPointF(x + w, y));
            p.setFont(font(9));
            p.setPen(kMuted);
            p.drawText(QRectF(x, y, w * 0.55, 50), Qt::AlignLeft | Qt::AlignVCenter, name);
            p.setFont(font(9, true));
            p.setPen(kInk);
            p.drawText(QRectF(x + w * 0.4, y, w * 0.6, 50), Qt::AlignRight | Qt::AlignVCenter, value);
            y += 50;
        }
        return y;
    };
    const FlightState& s = f.state;
    double apogeeT = NAN, landingT = NAN;
    for (const FlightEvent& e : f.events) {
        if (e.type == FlightEvent::Type::Apogee) apogeeT = e.tPlusS;
        if (e.type == FlightEvent::Type::Landing) landingT = e.tPlusS;
    }
    const double half = (W - 60) / 2;
    const double left = table(tr("Vuelo"), {
        {tr("Altura máxima sobre la rampa"), num(s.maxHeight, 1, " m")},
        {tr("Tiempo hasta el apogeo"), num(apogeeT, 1, " s")},
        {tr("Velocidad vertical máxima"), num(s.maxVerticalSpeed, 1, " m/s")},
        {tr("Velocidad máxima de caída"), num(s.maxDescentSpeed, 1, " m/s")},
        {tr("Duración del vuelo"), num(landingT, 1, " s")},
        {tr("Fase al final del archivo"), FlightMonitor::phaseName(s.phase)}}, 0, half, yy);
    const double right = table(tr("Recuperación"), {
        {tr("Rampa"), s.padKnown ? QStringLiteral("%1, %2").arg(s.pad.latitude, 0, 'f', 6).arg(s.pad.longitude, 0, 'f', 6) : QStringLiteral("—")},
        {tr("Última posición"), s.positionKnown ? QStringLiteral("%1, %2").arg(s.position.latitude, 0, 'f', 6).arg(s.position.longitude, 0, 'f', 6) : QStringLiteral("—")},
        {tr("Distancia a la rampa"), s.positionKnown && s.padKnown ? FlightMonitor::metres(s.distance) : QStringLiteral("—")},
        {tr("Rumbo desde la rampa"), s.positionKnown && s.padKnown && s.distance > 15 ? QStringLiteral("%1° (%2)").arg(s.bearing, 0, 'f', 0).arg(FlightMonitor::compassName(s.bearing)) : QStringLiteral("—")},
        {tr("Batería mínima"), num(f.minBatteryV, 2, " V")},
        {tr("Señal de radio mínima"), num(f.minRssiDbm, 0, " dBm")}}, half + 60, half, yy);
    yy = std::max(left, right) + 30;
    const auto caution = [&](const QString& text) {
        p.setFont(font(9));
        p.setPen(QColor(0x8F, 0x5F, 0x00));
        p.drawText(QRectF(0, yy, W, 45), Qt::AlignLeft | Qt::AlignVCenter, text);
        yy += 55;
    };
    if (!f.flew())
        caution(tr("▲ No se detectó un despegue en este archivo: los tiempos cuentan desde la primera muestra."));
    if (s.liftoffUncertaintyS > 0)
        caution(tr("▲ No había señal al despegar: los tiempos son aproximados y pueden fallar hasta %L1 s.").arg(s.liftoffUncertaintyS, 0, 'f', 0));
    if (s.maxHeightUncertain)
        caution(tr("▲ No había señal en el apogeo: la altura máxima real pudo ser mayor que la recibida."));
    const auto sum = [](const QMap<QString, int>& m) {
        QStringList parts;
        for (auto it = m.cbegin(); it != m.cend(); ++it)
            parts << QStringLiteral("%1: %2").arg(it.key()).arg(it.value());
        return parts.isEmpty() ? QStringLiteral("0") : parts.join(QStringLiteral(" · "));
    };
    yy = table(tr("Calidad de los datos"), {
        {tr("Muestras"), QLocale().toString(f.samples)},
        {tr("Duración del archivo"), num(f.durationS, 0, " s")},
        {tr("Hora de las muestras"), f.assumedRate ? tr("▲ no consta: tiempos y velocidades suponen 5 Hz") : tr("de recepción")},
        {tr("Filas ilegibles"), QString::number(f.skippedRows)},
        {tr("Tramas perdidas"), f.packetsLost < 0 ? tr("— (la trama no lleva contador)") : QString::number(f.packetsLost)},
        {tr("Fuera de rango, por campo"), sum(f.invalid)},
        {tr("Dudosas, por campo"), sum(f.suspect)}}, 0, W, yy) + 30;
    const QString xTitle = f.flew() ? tr("Tiempo desde el despegue (s)") : tr("Tiempo desde la primera muestra (s)");
    const double room = H - 50 - yy;
    chart(p, QRectF(0, yy, W, std::min(room, 1150.0)), f, tr("Altura sobre la rampa (m)"), xTitle, [](const Point& q) { return q.height; });
    footer(1);

    // --- Página 2: gráficas
    pdf.newPage();
    const double each = (H - 60) / 4 - 10;
    chart(p, QRectF(0, 0, W, each), f, tr("Velocidad vertical (m/s)"), xTitle, [](const Point& q) { return q.verticalSpeed; });
    chart(p, QRectF(0, each + 10, W, each), f, tr("Presión (hPa)"), xTitle, [](const Point& q) { return q.pressure; });
    chart(p, QRectF(0, 2 * (each + 10), W, each), f, tr("Temperatura (°C)"), xTitle, [](const Point& q) { return q.temperature; });
    groundTrack(p, QRectF(0, 3 * (each + 10), half, each), f, tr("Recorrido visto desde arriba"));
    chart(p, QRectF(half + 60, 3 * (each + 10), half, each), f, tr("Pitch (°)"), xTitle, [](const Point& q) { return q.pitch; });
    footer(2);
    if (!p.end()) {
        if (error) *error = tr("No se pudo escribir %1").arg(QDir::toNativeSeparators(outFile));
        return false;
    }
    return QFileInfo(outFile).size() > 0;
}

bool FlightReport::exportFlight(WindowManager* windows, const QString& source, const QString& outFile, bool pdf)
{
    windows->flushFiles();   // lo recibido hasta ahora, en disco
    QApplication::setOverrideCursor(Qt::WaitCursor);
    FlightRules rules;
    rules.liftoffHeightM = windows->config()->flight("liftoffHeightM");
    rules.apogeeDropM = windows->config()->flight("apogeeDropM");
    const FlightAnalysis flight = FlightFiles::analyze(source, rules);
    QString error = flight.error;
    const bool ok = flight.ok() && (pdf ? writePdf(flight, outFile, &error) : FlightFiles::writeKml(flight, outFile, &error));
    QApplication::restoreOverrideCursor();
    if (ok)
        windows->notifications()->post(Theme::Level::Ok, tr("Exportación"), tr("Guardado en %1").arg(QDir::toNativeSeparators(outFile)));
    else
        windows->notifications()->post(Theme::Level::Warn, tr("Exportación"), tr("No se pudo exportar: %1").arg(error));
    return ok;
}
