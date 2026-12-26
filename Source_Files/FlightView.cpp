#include "FlightView.h"

#include "CompareView.h"
#include "FitScrollArea.h"
#include "FlightReport.h"
#include "QrLabel.h"
#include "TopToolbar.h"
#include "VideoSubsystem.h"
#include "VoiceAnnouncer.h"
#include "WindowManager.h"
#include "core/bus/TelemetryBus.h"
#include "core/quality/QualityRules.h"
#include "infrastructure/storage/DataPaths.h"

#include <QCheckBox>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStorageInfo>
#include <QStyle>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <cmath>

namespace {

void setLevel(QLabel* label, Theme::Level level)
{
    static const char* const names[] = {"off", "ok", "warn", "crit"};
    if (label->property("level").toString() == QLatin1String(names[int(level)]))
        return;
    label->setProperty("level", names[int(level)]);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

QString speed(double v)
{
    if (!std::isfinite(v))
        return QStringLiteral("—");
    const double rounded = std::round(v * 10) / 10;
    return QLocale().toString(rounded == 0 ? 0.0 : rounded, 'f', 1) + QStringLiteral(" m/s");
}

} // namespace

FlightView::FlightView(WindowManager* windows, QWidget* parent)
    : QWidget(parent), m_wm(windows), m_flight(windows->flight())
{
    setWindowTitle(tr("XAE_003_Telemetry - Modo vuelo"));
    setWindowIcon(QIcon(":/assets/logo_xae.png"));
    m_freeDiskGb = [] {
        QString dir = DataPaths::dataRoot();
        while (!QFileInfo::exists(dir) && dir != QFileInfo(dir).absolutePath())
            dir = QFileInfo(dir).absolutePath();
        const QStorageInfo disk(dir);
        return disk.isValid() ? double(disk.bytesAvailable()) / 1e9 : -1.0;
    };

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    if (!m_wm->shell())
        outer->addWidget(new TopToolbar(m_wm, this));

    auto* content = new QWidget();
    auto* body = new QVBoxLayout(content);
    body->setContentsMargins(8, 6, 8, 6);
    body->setSpacing(6);
    body->addWidget(buildHero());
    body->addWidget(buildCards(), 2);
    auto* panels = new QHBoxLayout();
    panels->setSpacing(8);
    panels->addWidget(buildChecklist(), 3);
    panels->addWidget(buildRecovery(), 4);
    panels->addWidget(buildEvents(), 3);
    body->addLayout(panels, 3);
    body->addWidget(buildActions());
    outer->addWidget(new FitScrollArea(content, this), 1);

    // Las muestras pueden llegar a 200 Hz; la vista se redibuja 10 veces por segundo.
    m_refresh = new QTimer(this);
    m_refresh->setSingleShot(true);
    m_refresh->setInterval(100);
    connect(m_refresh, &QTimer::timeout, this, &FlightView::refreshCards);
    connect(m_flight, &FlightMonitor::updated, this, [this] {
        ++m_samplesThisSecond;
        if (!m_refresh->isActive())
            m_refresh->start();
    });
    connect(m_flight, &FlightMonitor::eventConfirmed, this, &FlightView::onFlightEvent);
    connect(m_wm, &WindowManager::dataResetRequested, this, [this] {
        m_events->clear();
        refresh();
    });
    m_slow = new QTimer(this);
    connect(m_slow, &QTimer::timeout, this, [this] {
        m_rateHz = m_samplesThisSecond;
        m_samplesThisSecond = 0;
        refreshCards();
        refreshChecklist();
    });
    m_slow->start(1000);

    for (const FlightEvent& e : m_flight->events())
        onFlightEvent(e);
    refresh();
}

QWidget* FlightView::buildHero()
{
    auto* hero = new QFrame(this);
    hero->setProperty("role", "card");
    auto* lay = new QGridLayout(hero);
    lay->setContentsMargins(16, 4, 16, 4);
    m_phase = new QLabel(hero);
    m_phase->setProperty("role", "hero");
    m_phase->setAccessibleName(tr("Fase del vuelo"));
    m_clock = new QLabel(hero);
    m_clock->setProperty("role", "heroMono");
    m_clock->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_clock->setAccessibleName(tr("Tiempo desde el despegue"));
    m_steps = new QLabel(hero);
    m_steps->setProperty("role", "heading");
    m_steps->setTextFormat(Qt::RichText);
    m_signal = new QLabel(hero);
    m_signal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    lay->addWidget(m_phase, 0, 0);
    lay->addWidget(m_clock, 0, 1);
    lay->addWidget(m_steps, 1, 0);
    lay->addWidget(m_signal, 1, 1);
    lay->setColumnStretch(0, 1);
    return hero;
}

void FlightView::addCard(const QString& name, QGridLayout* grid, int row, int column)
{
    auto* frame = new QFrame(this);
    frame->setProperty("role", "card");
    auto* lay = new QVBoxLayout(frame);
    lay->setContentsMargins(12, 4, 12, 4);
    lay->setSpacing(0);
    auto* title = new QLabel(name, frame);
    title->setProperty("role", "muted");
    auto* value = new QLabel(QStringLiteral("—"), frame);
    value->setProperty("role", "metric");
    value->setAccessibleName(name);
    auto* detail = new QLabel(frame);
    detail->setProperty("role", "muted");
    lay->addWidget(title);
    lay->addWidget(value, 1);
    lay->addWidget(detail);
    grid->addWidget(frame, row, column);
    m_cards.push_back({name, value, detail, frame});
}

QWidget* FlightView::buildCards()
{
    auto* box = new QWidget(this);
    auto* lay = new QVBoxLayout(box);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);
    auto* grid = new QGridLayout();
    grid->setSpacing(6);
    const QString names[] = {tr("Altura"), tr("Altura máxima"), tr("Velocidad vertical"), tr("Velocidad máxima"),
                             tr("Distancia a la rampa"), tr("Rumbo al cohete"), tr("Satélites"), tr("Caída estimada")};
    for (int i = 0; i < 8; ++i)
        addCard(names[i], grid, i / 4, i % 4);
    for (int c = 0; c < 4; ++c)
        grid->setColumnStretch(c, 1);
    lay->addLayout(grid, 1);
    // Solo con la trama ampliada: sin ella la fila no aparece (serían cuatro «—»).
    m_linkRow = new QWidget(box);
    auto* link = new QGridLayout(m_linkRow);
    link->setContentsMargins(0, 0, 0, 0);
    link->setSpacing(8);
    const QString linkNames[] = {tr("Batería"), tr("Señal de radio"), tr("Recuperación"), tr("Tramas perdidas")};
    for (int i = 0; i < 4; ++i) {
        addCard(linkNames[i], link, 0, i);
        link->setColumnStretch(i, 1);
    }
    m_linkRow->hide();
    lay->addWidget(m_linkRow);
    return box;
}

QWidget* FlightView::buildChecklist()
{
    auto* box = new QGroupBox(tr("Antes de lanzar"), this);
    auto* lay = new QVBoxLayout(box);
    m_ready = new QLabel(box);
    m_ready->setProperty("role", "title");
    lay->addWidget(m_ready);
    m_checks = new QVBoxLayout();
    m_checks->setSpacing(2);
    lay->addLayout(m_checks);
    for (const QString& item : m_wm->config()->flightChecklist()) {
        auto* check = new QCheckBox(item, box);
        connect(check, &QCheckBox::toggled, this, &FlightView::refreshChecklist);
        m_manual << check;
        lay->addWidget(check);
    }
    lay->addStretch();
    auto* note = new QLabel(tr("Ayuda al operador. La decisión de lanzar es del responsable del lanzamiento."), box);
    note->setProperty("role", "muted");
    note->setWordWrap(true);
    lay->addWidget(note);
    return box;
}

QWidget* FlightView::buildRecovery()
{
    auto* box = new QGroupBox(tr("Recuperación"), this);
    auto* lay = new QHBoxLayout(box);
    auto* left = new QVBoxLayout();
    m_position = new QLabel(box);
    m_position->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_position->setWordWrap(true);
    m_landing = new QLabel(box);
    m_landing->setWordWrap(true);
    m_landing->setProperty("role", "muted");
    m_landing->setToolTip(tr("Descenso a velocidad constante arrastrado por el viento. En descenso usa lo medido; "
                             "antes, el viento y la velocidad de caída de abajo. Sin modelo aerodinámico."));
    left->addWidget(m_position);
    left->addWidget(m_landing);
    auto* form = new QFormLayout();
    const auto spin = [this, box](double lo, double hi, const QString& suffix, int decimals) {
        auto* s = new QDoubleSpinBox(box);
        s->setRange(lo, hi);
        s->setDecimals(decimals);
        s->setSuffix(suffix);
        s->setKeyboardTracking(false);
        s->setMinimumWidth(112);   // el valor y su unidad, enteros
        connect(s, &QDoubleSpinBox::valueChanged, this, &FlightView::saveLandingInputs);
        return s;
    };
    const LandingInputs in = m_flight->landingInputs();
    m_wind = spin(0, 100, tr(" m/s"), 1);
    m_windFrom = spin(0, 360, QStringLiteral("°"), 0);
    m_descent = spin(0.5, 200, tr(" m/s"), 1);
    m_apogee = spin(0, 30000, QStringLiteral(" m"), 0);
    m_apogee->setSpecialValueText(tr("sin estimar"));
    for (const auto& [box2, value] : {std::pair{m_wind, in.windSpeedMps}, {m_windFrom, in.windFromDeg},
                                      {m_descent, in.descentRateMps}, {m_apogee, in.expectedApogeeM}}) {
        const QSignalBlocker blocker(box2);
        box2->setValue(value);
    }
    auto* windRow = new QHBoxLayout();
    windRow->addWidget(m_wind);
    windRow->addWidget(new QLabel(tr("desde"), box));
    windRow->addWidget(m_windFrom);
    form->addRow(tr("Viento:"), windRow);
    form->addRow(tr("Caída con paracaídas:"), m_descent);
    form->addRow(tr("Apogeo esperado:"), m_apogee);
    left->addLayout(form);
    left->addStretch();
    m_copy = new QPushButton(tr("Copiar posición"), box);
    connect(m_copy, &QPushButton::clicked, this, [this] {
        const FlightState& s = m_flight->state();
        QGuiApplication::clipboard()->setText(QStringLiteral("%1, %2").arg(s.position.latitude, 0, 'f', 6)
                                                  .arg(s.position.longitude, 0, 'f', 6));
    });
    left->addWidget(m_copy, 0, Qt::AlignLeft);
    lay->addLayout(left, 1);
    auto* right = new QVBoxLayout();
    m_qr = new QrLabel(box);
    m_qr->setToolTip(tr("Apunte la cámara del celular: abre la última posición en Google Maps"));
    right->addWidget(m_qr, 1);
    lay->addLayout(right);

    m_save = new QTimer(this);
    m_save->setSingleShot(true);
    m_save->setInterval(800);
    connect(m_save, &QTimer::timeout, this, [this] {
        const LandingInputs v = m_flight->landingInputs();
        QString error;
        if (!m_wm->config()->saveUserValues(QJsonObject{{"flight.windSpeedMps", v.windSpeedMps}, {"flight.windFromDeg", v.windFromDeg},
                                                        {"flight.descentRateMps", v.descentRateMps},
                                                        {"flight.expectedApogeeM", v.expectedApogeeM}}, &error))
            m_wm->notifications()->post(Theme::Level::Warn, tr("Configuración"), tr("No se pudo guardar el viento: %1").arg(error));
    });
    return box;
}

QWidget* FlightView::buildEvents()
{
    auto* box = new QGroupBox(tr("Eventos"), this);
    auto* lay = new QVBoxLayout(box);
    m_events = new QListWidget(box);
    m_events->setAccessibleName(tr("Eventos del vuelo"));
    m_events->setMinimumHeight(80);
    lay->addWidget(m_events, 1);
    m_pad = new QPushButton(tr("Fijar la rampa aquí"), box);
    m_pad->setToolTip(tr("Toma la última posición y altura como punto de lanzamiento (antes del despegue)"));
    connect(m_pad, &QPushButton::clicked, this, [this] { m_flight->setPadHere(); });
    lay->addWidget(m_pad, 0, Qt::AlignLeft);
    return box;
}

QWidget* FlightView::buildActions()
{
    auto* row = new QWidget(this);
    auto* lay = new QHBoxLayout(row);
    lay->setContentsMargins(0, 0, 0, 0);
    const auto button = [&](const QString& text, const QString& tip, std::function<void()> fn) {
        auto* b = new QPushButton(text, row);
        b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, std::move(fn));
        lay->addWidget(b);
        return b;
    };
    button(tr("Informe PDF…"), tr("Resumen del vuelo actual con gráficas, máximos y eventos"), [this] { exportFile(true); });
    button(tr("Google Earth (KML)…"), tr("Trayectoria, apogeo y aterrizaje del vuelo actual"), [this] { exportFile(false); });
    button(tr("Comparar vuelos…"), tr("Superpone dos vuelos, o un vuelo y una simulación de OpenRocket"), [this] {
        auto* compare = new CompareView(m_wm);
        compare->setAttribute(Qt::WA_DeleteOnClose);
        compare->setAttribute(Qt::WA_QuitOnClose, false);   // no mantiene abierta la aplicación
        compare->show();
    });
    lay->addStretch();
    auto* voice = new QCheckBox(tr("Avisos hablados"), row);
    voice->setChecked(m_wm->voice()->isEnabled());
    connect(voice, &QCheckBox::toggled, this, [this](bool on) {
        m_wm->voice()->setEnabled(on);
        m_wm->config()->saveUserValues(QJsonObject{{"flight.voice", on}}, nullptr);
        if (on)
            m_wm->voice()->announce(tr("Avisos hablados activados"), FlightMonitor::Tone::Info);
    });
    lay->addWidget(voice);
    button(tr("Vista en el celular…"), tr("Página de solo lectura en la red local, con código QR"), [this] { emit mobileViewRequested(); });
    button(tr("Pantalla para el público"), tr("Fase, altura y velocidad a pantalla completa, en el segundo monitor si hay"),
           [this] { emit publicViewRequested(); });
    return row;
}

void FlightView::saveLandingInputs()
{
    m_flight->setLandingInputs({m_descent->value(), m_wind->value(), m_windFrom->value(), m_apogee->value()});
    m_save->start();
}

void FlightView::setCard(const QString& name, const QString& value, const QString& detail)
{
    for (const Card& c : std::as_const(m_cards)) {
        if (c.name != name)
            continue;
        c.value->setText(value);
        c.detail->setText(detail);
        return;
    }
}

void FlightView::refresh()
{
    refreshCards();
    refreshChecklist();
}

void FlightView::refreshCards()
{
    const FlightState& s = m_flight->state();
    m_phase->setText(FlightMonitor::phaseName(s.phase));
    m_clock->setText(FlightMonitor::missionTime(s));
    m_clock->setToolTip(s.liftoffUncertaintyS > 0 ? tr("No había señal al despegar: puede fallar hasta %L1 s").arg(s.liftoffUncertaintyS, 0, 'f', 0) : QString());
    // Los cuatro pasos: los hechos con ✔, el actual en negrita.
    const QString steps[] = {tr("Rampa"), tr("Ascenso"), tr("Descenso"), tr("En tierra")};
    QStringList line;
    for (int i = 0; i < 4; ++i) {
        const int current = int(s.phase) - 1;
        line << (i < current ? QStringLiteral("✔ ") + steps[i] : i == current ? "<b>● " + steps[i] + "</b>" : QStringLiteral("○ ") + steps[i]);
    }
    m_steps->setText(line.join(QStringLiteral(" &nbsp;→&nbsp; ")));

    const double age = m_flight->sampleAgeS();
    if (m_wm->modoArchivo()) {
        m_signal->setText(tr("Reproduciendo %1").arg(m_wm->archivoActual()));
        setLevel(m_signal, Theme::Level::Off);
    } else if (age < 0) {
        m_signal->setText(tr("○ Sin telemetría"));
        setLevel(m_signal, Theme::Level::Off);
    } else {
        const Theme::Level level = m_flight->signalLost() ? Theme::Level::Crit : age > 2 ? Theme::Level::Warn : Theme::Level::Ok;
        m_signal->setText(tr("%1 Última trama hace %L2 s · %3 Hz").arg(Theme::levelGlyph(level)).arg(age, 0, 'f', 1).arg(m_rateHz, 0, 'f', 0));
        setLevel(m_signal, level);
    }

    setCard(tr("Altura"), FlightMonitor::metres(s.height), tr("sobre la rampa"));
    setCard(tr("Altura máxima"), FlightMonitor::metres(s.maxHeight));
    for (const FlightEvent& e : m_flight->events())
        if (e.type == FlightEvent::Type::Apogee)
            setCard(tr("Altura máxima"), FlightMonitor::metres(s.maxHeight), tr("apogeo en %1").arg(FlightMonitor::missionTime(e.tPlusS)));
    if (s.maxHeightUncertain)
        setCard(tr("Altura máxima"), FlightMonitor::metres(s.maxHeight), tr("o más: sin señal en el apogeo"));
    setCard(tr("Velocidad vertical"), speed(s.verticalSpeed),
            !std::isfinite(s.verticalSpeed) ? QString() : s.verticalSpeed > 0.5 ? tr("subiendo") : s.verticalSpeed < -0.5 ? tr("bajando") : tr("estable"));
    setCard(tr("Velocidad máxima"), speed(s.maxVerticalSpeed),
            std::isfinite(s.maxDescentSpeed) ? tr("bajando, %1").arg(speed(s.maxDescentSpeed)) : QString());
    setCard(tr("Distancia a la rampa"), s.positionKnown ? FlightMonitor::metres(s.distance) : QStringLiteral("—"),
            std::isfinite(s.maxDistance) ? tr("máxima, %1").arg(FlightMonitor::metres(s.maxDistance)) : QString());
    // A pocos metros el rumbo es ruido del GPS.
    const bool bearing = s.positionKnown && s.distance > 15;
    setCard(tr("Rumbo al cohete"), bearing ? QStringLiteral("%1°").arg(s.bearing, 0, 'f', 0) : QStringLiteral("—"),
            bearing ? FlightMonitor::compassName(s.bearing) : tr("menos de 15 m"));
    if (!s.positionKnown || !s.padKnown)
        setCard(tr("Rumbo al cohete"), QStringLiteral("—"));
    const SensorData& d = m_flight->lastSample();
    const double sats = m_flight->hasSample() ? d.numeric(SensorField::Satellites) : FlightState::kNaN;
    const double hdop = m_flight->hasSample() ? d.numeric(SensorField::Hdop) : FlightState::kNaN;
    setCard(tr("Satélites"), std::isfinite(sats) ? QString::number(int(sats)) : QStringLiteral("—"),
            std::isfinite(hdop) ? QStringLiteral("HDOP %L1").arg(hdop, 0, 'f', 1) : QString());
    const LandingEstimate l = m_flight->landing();
    setCard(tr("Caída estimada"), l.valid() ? FlightMonitor::metres(l.distanceFromPad) : QStringLiteral("—"),
            l.valid() ? tr("al %1, en %2 s").arg(FlightMonitor::compassName(l.bearingFromPad)).arg(l.secondsToLanding, 0, 'f', 0) : QString());

    const PacketCounter packets = m_flight->packets();
    m_linkRow->setVisible(m_flight->hasSample() && d.link.any());
    setCard(tr("Batería"), std::isfinite(d.link.batteryV) ? QStringLiteral("%L1 V").arg(double(d.link.batteryV), 0, 'f', 2) : QStringLiteral("—"));
    setCard(tr("Señal de radio"), std::isfinite(d.link.rssiDbm) ? QStringLiteral("%1 dBm").arg(double(d.link.rssiDbm), 0, 'f', 0) : QStringLiteral("—"));
    setCard(tr("Recuperación"), FlightMonitor::deployName(d.link.deploy));
    setCard(tr("Tramas perdidas"), packets.received ? QStringLiteral("%L1 %").arg(packets.lossPercent(), 0, 'f', 1) : QStringLiteral("—"),
            packets.received ? tr("%1 de %2").arg(packets.lost).arg(packets.received + packets.lost) : QString());
    m_pad->setEnabled(s.phase == FlightPhase::Pad || (s.phase == FlightPhase::Unknown && s.positionKnown));
    refreshRecovery();
}

void FlightView::refreshRecovery()
{
    const FlightState& s = m_flight->state();
    m_copy->setEnabled(s.positionKnown);
    if (!s.positionKnown) {
        m_position->setText(tr("Sin posición GPS válida todavía."));
        m_landing->clear();
        m_qrText.clear();
        m_qr->setText(QString());
        return;
    }
    const QString when = s.positionUtcMs > 0 ? QDateTime::fromMSecsSinceEpoch(s.positionUtcMs).toString(QStringLiteral("HH:mm:ss")) : QStringLiteral("—");
    m_position->setText(tr("Última posición (%1):\n%2, %3").arg(when).arg(s.position.latitude, 0, 'f', 6).arg(s.position.longitude, 0, 'f', 6));
    const LandingEstimate l = m_flight->landing();
    if (l.valid())
        m_landing->setText(tr("Caída estimada: %1, %2 (± %3 m, %4)").arg(l.point.latitude, 0, 'f', 6).arg(l.point.longitude, 0, 'f', 6)
                               .arg(l.radiusM, 0, 'f', 0)
                               .arg(l.basis == LandingEstimate::Basis::Measured ? tr("con lo medido en descenso")
                                    : l.basis == LandingEstimate::Basis::Ballistic ? tr("subida balística y viento indicado")
                                                                                   : tr("con el apogeo y el viento indicados")));
    else if (s.phase == FlightPhase::Landed)
        m_landing->setText(tr("El cohete está en tierra."));
    else if (s.phase == FlightPhase::Pad)
        m_landing->setText(tr("Indique el apogeo esperado para estimar la caída."));
    else
        m_landing->setText(tr("Sin estimación de caída con los datos actuales."));
    // El código cambia como mucho con la quinta cifra decimal (1 m): en la rampa
    // no parpadea con el ruido del GPS y se puede fotografiar.
    m_qrText = QStringLiteral("https://maps.google.com/?q=%1,%2").arg(s.position.latitude, 0, 'f', 5).arg(s.position.longitude, 0, 'f', 5);
    m_qr->setText(m_qrText);
}

PreflightChecks::Inputs FlightView::gather() const
{
    PreflightChecks::Inputs in;
    const SensorManager* manager = m_wm->sensorManager();
    const SensorData& d = m_flight->lastSample();
    in.replay = m_wm->modoArchivo();
    in.linkOpen = manager && manager->linkState() == SensorManager::Open;
    in.sampleAgeS = m_flight->sampleAgeS();
    in.rateHz = m_rateHz;
    if (m_flight->hasSample()) {
        const double hdop = d.numeric(SensorField::Hdop);
        in.satellites = d.satellites;
        in.hdop = std::isfinite(hdop) ? hdop : -1;
        in.batteryV = std::isfinite(d.link.batteryV) ? double(d.link.batteryV) : -1;
    }
    in.minSatellites = QualityRules::fromConfig(*m_wm->config()).minSats();
    in.heightKnown = std::isfinite(m_flight->state().height);
    in.onPad = m_flight->state().phase == FlightPhase::Pad || m_flight->state().inFlight();
    in.recording = m_wm->isRecording();
    in.storageOk = !m_wm->storageFailed();
    in.freeDiskGb = m_freeDiskGb ? m_freeDiskGb() : -1;
    in.minDiskGb = m_wm->config()->flight("minDiskGb");
    in.minBatteryV = m_wm->config()->flight("minBatteryV");
    if (const VideoSubsystem* video = m_wm->videoSubsystem()) {
        in.cameras = video->channelCount();
        in.camerasConnected = video->connectedCount();
    }
    if (m_flight->packets().received > 20)
        in.packetLossPercent = m_flight->packets().lossPercent();
    return in;
}

void FlightView::refreshChecklist()
{
    const QVector<PreflightChecks::Item> items = PreflightChecks::run(gather());
    while (m_checkLabels.size() < items.size()) {
        auto* label = new QLabel(this);
        label->setWordWrap(true);
        m_checks->addWidget(label);
        m_checkLabels << label;
    }
    for (int i = 0; i < m_checkLabels.size(); ++i) {
        m_checkLabels[i]->setVisible(i < items.size());
        if (i >= items.size())
            continue;
        m_checkLabels[i]->setText(QStringLiteral("%1 %2: %3").arg(Theme::levelGlyph(items[i].level), items[i].name, items[i].detail));
        setLevel(m_checkLabels[i], items[i].level);
    }
    int pending = 0;
    for (const QCheckBox* c : std::as_const(m_manual))
        pending += c->isChecked() ? 0 : 1;
    const FlightPhase phase = m_flight->state().phase;
    if (phase == FlightPhase::Ascent || phase == FlightPhase::Descent) {
        m_ready->setText(tr("● En vuelo"));
        setLevel(m_ready, Theme::Level::Off);
    } else if (!PreflightChecks::ready(items)) {
        m_ready->setText(tr("✖ No listo"));
        setLevel(m_ready, Theme::Level::Crit);
    } else if (pending) {
        m_ready->setText(tr("▲ Faltan %1 comprobaciones manuales").arg(pending));
        setLevel(m_ready, Theme::Level::Warn);
    } else {
        m_ready->setText(tr("✔ Listo"));
        setLevel(m_ready, Theme::Level::Ok);
    }
}

void FlightView::onFlightEvent(const FlightEvent& e)
{
    if (e.withdrawn) {
        m_events->clear();
        for (const FlightEvent& valid : m_flight->events())
            onFlightEvent(valid);
        return;
    }
    const QString clock = e.utcMs > 0 ? QDateTime::fromMSecsSinceEpoch(e.utcMs).toString(QStringLiteral("HH:mm:ss")) : QStringLiteral("—");
    QString line = QStringLiteral("%1  %2  %3").arg(clock, FlightMonitor::missionTime(e.tPlusS), FlightMonitor::eventName(e.type));
    if (e.type == FlightEvent::Type::Apogee)
        line += QStringLiteral("  ") + FlightMonitor::metres(e.height);
    m_events->addItem(line);
    m_events->scrollToBottom();
}

// Informe o KML del archivo que se está viendo: la sesión en vivo o el reproducido.
void FlightView::exportFile(bool pdf)
{
    const QString source = m_wm->currentSamplesPath();
    if (source.isEmpty() || !QFileInfo::exists(source)) {
        m_wm->notifications()->post(Theme::Level::Warn, tr("Exportación"), tr("Todavía no hay datos que exportar"));
        return;
    }
    const QFileInfo info(source);
    const QString base = info.fileName() == QLatin1String("samples.csv") ? info.absoluteDir().dirName() : info.completeBaseName();
    const QString out = QFileDialog::getSaveFileName(this, pdf ? tr("Guardar informe") : tr("Guardar KML"),
                                                     QDir::home().filePath(QStringLiteral("Documents/%1.%2").arg(base, pdf ? "pdf" : "kml")),
                                                     pdf ? tr("PDF (*.pdf)") : tr("Google Earth (*.kml)"));
    if (!out.isEmpty() && FlightReport::exportFlight(m_wm, source, out, pdf))
        QDesktopServices::openUrl(QUrl::fromLocalFile(out));
}

QString FlightView::metric(const QString& name) const
{
    for (const Card& c : m_cards)
        if (c.name == name)
            return c.value->text();
    return QString();
}

QString FlightView::phaseText() const { return m_phase->text(); }

QString FlightView::readyText() const { return m_ready->text(); }

QStringList FlightView::eventLines() const
{
    QStringList out;
    for (int i = 0; i < m_events->count(); ++i)
        out << m_events->item(i)->text();
    return out;
}
