#include "ViewersPanel.h"

#include "infrastructure/process/ProcessSupervisor.h"
#include "infrastructure/storage/DataPaths.h"

#include <QDir>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

struct ViewerInfo {
    const char* name;
    const char* title;
    const char* detail;
};

const ViewerInfo kViewers[] = {
    {"visor", "Mapa 3D y ángulo de ataque (FRECCIA_XAE)",
     "Mapa 3D Cesium (2/3 de la ventana) y modelo 3D de actitud (1/3; carga de .stl). Arranca también el "
     "servidor del mapa. Ejecutable FRECCIA_XAE (clave viewer.path)."},
    {"mapa", "Servidor del mapa 3D (Cesium, sin ventana)",
     "Sirve la página del mapa que muestra el visor y se detiene con él. Necesita Python con Flask, "
     "TileServer-GL y un .mbtiles (claves map.*). Con map.url se usa ese servidor y no hace falta este."},
};

QString stateName(int state)
{
    switch (state) {
    case ProcessSupervisor::Starting:   return QStringLiteral("○ arrancando");
    case ProcessSupervisor::Running:    return QStringLiteral("✔ en marcha");
    case ProcessSupervisor::Restarting: return QStringLiteral("▲ reiniciando");
    case ProcessSupervisor::Stopping:   return QStringLiteral("○ deteniéndose");
    case ProcessSupervisor::Failed:     return QStringLiteral("✖ falló");
    default:                            return QStringLiteral("○ detenido");
    }
}

} // namespace

ViewersPanel::ViewersPanel(ProcessSupervisor* processes, std::function<QString(const QString&)> start, QWidget* parent)
    : QWidget(parent), m_processes(processes), m_start(std::move(start))
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 12, 12, 12);
    auto* title = new QLabel("Visores externos", this);
    title->setProperty("role", "title");
    lay->addWidget(title);
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(12);
    int row = 0;
    for (const ViewerInfo& v : kViewers) {
        const QString name = QString::fromLatin1(v.name);
        auto* card = new QFrame(this);
        card->setProperty("role", "card");
        auto* cl = new QGridLayout(card);
        auto* t = new QLabel(QString::fromUtf8(v.title), card);
        t->setProperty("role", "heading");
        auto* d = new QLabel(QString::fromUtf8(v.detail) + "\nRegistro: "
                                 + QDir::toNativeSeparators(DataPaths::logsDir() + "/" + name + ".log"), card);
        d->setProperty("role", "muted");
        d->setWordWrap(true);
        auto* state = new QLabel(card);
        state->setAccessibleName(QStringLiteral("Estado de %1").arg(QString::fromUtf8(v.title)));
        auto* startButton = new QPushButton("Iniciar", card);
        startButton->setProperty("variant", "primary");
        auto* stopButton = new QPushButton("Detener", card);
        cl->addWidget(t, 0, 0, 1, 3);
        cl->addWidget(d, 1, 0, 1, 3);
        cl->addWidget(state, 2, 0);
        cl->addWidget(startButton, 2, 1);
        cl->addWidget(stopButton, 2, 2);
        cl->setColumnStretch(0, 1);
        grid->addWidget(card, row++, 0);
        m_states.insert(name, state);
        m_startButtons.insert(name, startButton);
        m_stopButtons.insert(name, stopButton);
        connect(startButton, &QPushButton::clicked, this, [this, name] { startViewer(name); });
        connect(stopButton, &QPushButton::clicked, this, [this, name] { stopViewer(name); });
    }
    lay->addLayout(grid);
    m_message = new QLabel(this);
    m_message->setWordWrap(true);
    lay->addWidget(m_message);
    auto* note = new QLabel("El mapa se abre en su propia ventana. Integrarlo dentro de esta aplicación "
                            "(teselas raster, mapa embebido) es la fase pendiente de ADR-0005.", this);
    note->setProperty("role", "muted");
    note->setWordWrap(true);
    lay->addWidget(note);
    lay->addStretch();
    if (m_processes)
        connect(m_processes, &ProcessSupervisor::stateChanged, this, [this] { refresh(); });
    refresh();
}

QString ViewersPanel::stateText(const QString& name) const
{
    const QLabel* l = m_states.value(name);
    return l ? l->text() : QString();
}

bool ViewersPanel::startViewer(const QString& name)
{
    const QString problem = m_start ? m_start(name) : QStringLiteral("Lanzador no disponible");
    m_message->setText(problem.isEmpty() ? QString() : QStringLiteral("✖ %1").arg(problem));
    m_message->setProperty("level", problem.isEmpty() ? "ok" : "crit");
    refresh();
    return problem.isEmpty();
}

void ViewersPanel::stopViewer(const QString& name)
{
    if (m_processes)
        m_processes->stop(name);
    refresh();
}

void ViewersPanel::refresh()
{
    for (auto it = m_states.cbegin(); it != m_states.cend(); ++it) {
        const int state = m_processes && m_processes->names().contains(it.key())
                              ? int(m_processes->state(it.key())) : int(ProcessSupervisor::Stopped);
        it.value()->setText(stateName(state));
        const bool active = state == ProcessSupervisor::Starting || state == ProcessSupervisor::Running
                            || state == ProcessSupervisor::Restarting;
        m_startButtons.value(it.key())->setEnabled(!active);
        m_stopButtons.value(it.key())->setEnabled(active);
    }
}
