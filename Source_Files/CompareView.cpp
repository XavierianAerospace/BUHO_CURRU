#include "CompareView.h"

#include "FlightMonitor.h"
#include "Theme.h"
#include "WindowManager.h"
#include "infrastructure/storage/DataPaths.h"

#include <QChart>
#include <QChartView>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLegend>
#include <QLineSeries>
#include <QLocale>
#include <QPushButton>
#include <QTableWidget>
#include <QValueAxis>
#include <QVBoxLayout>

#include <cmath>

namespace {

// Como mucho dos puntos (mínimo y máximo) por cada una de 1500 columnas.
QList<QPointF> thin(const FlightAnalysis& f, double FlightAnalysis::Point::*value)
{
    QList<QPointF> out;
    if (f.points.isEmpty())
        return out;
    const auto [t0, t1] = f.window();
    const double span = std::max(1e-6, t1 - t0);
    int column = -1;
    QPointF lo, hi;
    const auto flush = [&] {
        if (column < 0) return;
        if (lo.x() <= hi.x()) out << lo << hi; else out << hi << lo;
    };
    for (const FlightAnalysis::Point& p : f.points) {
        const double v = p.*value;
        if (!std::isfinite(v) || p.t < t0 || p.t > t1) continue;
        const int c = int((p.t - t0) / span * 1500);
        const QPointF q(p.t, v);
        if (c != column) { flush(); column = c; lo = hi = q; }
        if (v < lo.y()) lo = q;
        if (v > hi.y()) hi = q;
    }
    flush();
    return out;
}

QString value(double v, int decimals, const char* unit)
{
    return std::isfinite(v) ? QLocale().toString(v, 'f', decimals) + QLatin1String(unit) : QStringLiteral("—");
}

} // namespace

CompareView::CompareView(WindowManager* windows, QWidget* parent) : QWidget(parent), m_wm(windows)
{
    setWindowTitle(tr("XAE_003_Telemetry - Comparar vuelos"));
    setWindowIcon(QIcon(":/assets/logo_xae.png"));
    resize(1100, 720);
    auto* lay = new QVBoxLayout(this);
    auto* pick = new QHBoxLayout();
    for (int i = 0; i < 2; ++i) {
        auto* b = new QPushButton(i == 0 ? tr("Vuelo A…") : tr("Vuelo B o simulación…"), this);
        b->setToolTip(tr("Una sesión (samples.csv), una grabación o una exportación CSV de OpenRocket"));
        connect(b, &QPushButton::clicked, this, [this, i] { choose(i); });
        m_names[std::size_t(i)] = new QLabel(tr("sin elegir"), this);
        pick->addWidget(b);
        pick->addWidget(m_names[std::size_t(i)], 1);
    }
    lay->addLayout(pick);
    m_message = new QLabel(this);
    m_message->setWordWrap(true);
    m_message->hide();
    lay->addWidget(m_message);
    const auto view = [this](const QString& title) {
        auto* v = new QChartView(new QChart(), this);
        v->setRenderHint(QPainter::Antialiasing);
        v->setAccessibleName(title);
        v->chart()->setTitle(title);
        v->setMinimumHeight(180);
        return v;
    };
    m_height = view(tr("Altura sobre la rampa (m)"));
    m_speed = view(tr("Velocidad vertical (m/s)"));
    lay->addWidget(m_height, 3);
    lay->addWidget(m_speed, 2);
    m_table = new QTableWidget(6, 3, this);
    m_table->setHorizontalHeaderLabels({tr("A"), tr("B"), tr("B − A")});
    m_table->setVerticalHeaderLabels({tr("Altura máxima"), tr("Tiempo hasta el apogeo"), tr("Velocidad máxima"),
                                      tr("Velocidad de caída"), tr("Duración del vuelo"), tr("Distancia a la rampa")});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAccessibleName(tr("Resumen de la comparación"));
    m_table->setFixedHeight(m_table->horizontalHeader()->sizeHint().height() + 6 * m_table->rowHeight(0) + 4);
    lay->addWidget(m_table);
    connect(m_wm, &WindowManager::themeChanged, this, [this](Theme::Mode) { redraw(); });
    redraw();
}

void CompareView::choose(int slot)
{
    const QString file = QFileDialog::getOpenFileName(this, tr("Elegir vuelo"), DataPaths::sessionsDir(),
                                                      tr("Vuelos y simulaciones (*.csv *.txt)"));
    if (!file.isEmpty())
        load(slot, file);
}

bool CompareView::load(int slot, const QString& path)
{
    FlightRules rules;
    rules.liftoffHeightM = m_wm->config()->flight("liftoffHeightM");
    rules.apogeeDropM = m_wm->config()->flight("apogeeDropM");
    const FlightAnalysis f = FlightFiles::load(path, rules);
    m_message->setVisible(!f.ok() || !f.flew() || f.assumedRate);
    if (!f.ok()) {
        m_message->setText(tr("✖ No se pudo abrir %1: %2").arg(QFileInfo(path).fileName(), f.error));
        return false;
    }
    if (!f.flew())
        m_message->setText(tr("▲ En %1 no se detectó un despegue: se alinea por su primera muestra.").arg(f.name));
    else if (f.assumedRate)
        m_message->setText(tr("▲ %1 no trae la hora de las muestras: sus tiempos y velocidades suponen 5 Hz.").arg(f.name));
    m_flights[std::size_t(slot)] = f;
    m_names[std::size_t(slot)]->setText(f.name);
    redraw();
    return true;
}

void CompareView::redraw()
{
    const Theme::Palette& pal = Theme::palette(m_wm->themeMode());
    const QColor colors[] = {Theme::familyColor(m_wm->themeMode(), Theme::Family::Attitude),
                             Theme::familyColor(m_wm->themeMode(), Theme::Family::Gnss)};
    const auto fill = [&](QChartView* view, double FlightAnalysis::Point::*member) {
        QChart* chart = view->chart();
        chart->removeAllSeries();
        for (QAbstractAxis* a : chart->axes()) {
            chart->removeAxis(a);
            delete a;
        }
        chart->setBackgroundBrush(pal.surface);
        chart->setTitleBrush(pal.text);
        chart->legend()->setLabelColor(pal.text);
        auto* x = new QValueAxis(chart);
        auto* y = new QValueAxis(chart);
        x->setTitleText(tr("Tiempo desde el despegue (s)"));
        for (QValueAxis* a : {x, y}) {
            a->setLabelsColor(pal.textMuted);
            a->setGridLineColor(pal.border);
            a->setTitleBrush(pal.textMuted);
            a->setLabelFormat(QStringLiteral("%.0f"));
        }
        chart->addAxis(x, Qt::AlignBottom);
        chart->addAxis(y, Qt::AlignLeft);
        double t0 = 0, t1 = 1, lo = 0, hi = 1;
        for (int i = 0; i < 2; ++i) {
            const FlightAnalysis& f = m_flights[std::size_t(i)];
            const QList<QPointF> points = thin(f, member);
            if (points.isEmpty())
                continue;
            auto* s = new QLineSeries(chart);
            s->setName(QStringLiteral("%1 · %2").arg(QChar('A' + i)).arg(f.name));
            // También distinguibles sin color: B va a trazos.
            s->setPen(QPen(colors[i], 2, i ? Qt::DashLine : Qt::SolidLine));
            s->replace(points);
            chart->addSeries(s);
            s->attachAxis(x);
            s->attachAxis(y);
            for (const QPointF& p : points) {
                t0 = std::min(t0, p.x()); t1 = std::max(t1, p.x());
                lo = std::min(lo, p.y()); hi = std::max(hi, p.y());
            }
        }
        x->setRange(t0, t1);
        y->setRange(lo, hi + (hi - lo) * 0.05);
        x->applyNiceNumbers();
        y->applyNiceNumbers();
    };
    fill(m_height, &FlightAnalysis::Point::height);
    fill(m_speed, &FlightAnalysis::Point::verticalSpeed);

    const auto metrics = [](const FlightAnalysis& f) {
        std::array<double, 6> v;
        v.fill(FlightState::kNaN);
        if (!f.ok() || f.samples == 0)
            return v;
        v[0] = f.state.maxHeight;
        for (const FlightEvent& e : f.events) {
            if (e.type == FlightEvent::Type::Apogee) v[1] = e.tPlusS;
            if (e.type == FlightEvent::Type::Landing) v[4] = e.tPlusS;
        }
        v[2] = f.state.maxVerticalSpeed;
        v[3] = f.state.maxDescentSpeed;
        if (f.state.positionKnown && f.state.padKnown) v[5] = f.state.distance;
        return v;
    };
    const std::array<double, 6> a = metrics(m_flights[0]), b = metrics(m_flights[1]);
    const char* const units[] = {" m", " s", " m/s", " m/s", " s", " m"};
    for (int row = 0; row < 6; ++row) {
        const auto r = std::size_t(row);
        const double diff = b[r] - a[r];
        QString text = value(diff, 1, units[row]);
        if (std::isfinite(diff) && diff > 0)
            text.prepend('+');
        if (std::isfinite(diff) && std::fabs(a[r]) > 1e-6)
            text += QStringLiteral(" (%1 %)").arg(100 * diff / a[r], 0, 'f', 1);
        const QString cells[] = {value(a[r], 1, units[row]), value(b[r], 1, units[row]), text};
        for (int c = 0; c < 3; ++c) {
            auto* item = new QTableWidgetItem(cells[c]);
            item->setTextAlignment(Qt::AlignCenter);
            m_table->setItem(row, c, item);
        }
    }
}

QString CompareView::cell(int row, int column) const
{
    const QTableWidgetItem* item = m_table->item(row, column);
    return item ? item->text() : QString();
}

QString CompareView::message() const { return m_message->isHidden() ? QString() : m_message->text(); }
