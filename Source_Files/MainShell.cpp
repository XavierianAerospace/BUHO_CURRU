#include "MainShell.h"
#include "Graph3DWindow.h"
#include "widget.h"
#include "infrastructure/process/ProcessSupervisor.h"

#include <QLabel>
#include <QStatusBar>
#include <QTabWidget>

namespace {

QString linkText(int state)
{
    switch (state) {
    case SensorManager::Open:         return QStringLiteral("abierto");
    case SensorManager::Opening:      return QStringLiteral("abriendo");
    case SensorManager::Reconnecting: return QStringLiteral("reconectando");
    default:                          return QStringLiteral("cerrado");
    }
}

QString processText(int state)
{
    switch (state) {
    case ProcessSupervisor::Starting:   return QStringLiteral("arrancando");
    case ProcessSupervisor::Running:    return QStringLiteral("en marcha");
    case ProcessSupervisor::Restarting: return QStringLiteral("reiniciando");
    case ProcessSupervisor::Stopping:   return QStringLiteral("deteniéndose");
    case ProcessSupervisor::Failed:     return QStringLiteral("falló");
    default:                            return QStringLiteral("detenido");
    }
}

} // namespace

MainShell::MainShell(WindowManager* windows, ProcessSupervisor* processes, QWidget* parent)
    : QMainWindow(parent), m_wm(windows)
{
    setWindowTitle("FRECCIA_XAE - BUHO_CURRU");
    setWindowIcon(QIcon(":/assets/logo_xae.png"));
    m_tabs = new QTabWidget(this);
    m_tabs->setDocumentMode(true);
    setCentralWidget(m_tabs);

    m_link = addStatus("COM: —");
    m_session = addStatus("Sesión: 00:00:00");
    m_recording = addStatus("REC: no");
    m_reception = addStatus(m_wm->isReceivingEnabled() ? "Recepción: activa" : "Recepción: detenida");
    m_external = addStatus("Visores externos: ninguno");

    connect(m_wm, &WindowManager::sessionTimerUpdated, this,
            [this](const QString& t) { m_session->setText("Sesión: " + t); });
    connect(m_wm, &WindowManager::recordingStatusChanged, this,
            [this](bool on) { m_recording->setText(on ? "REC: grabando" : "REC: no"); });
    connect(m_wm, &WindowManager::recordingTimerUpdated, this, [this](const QString& t) {
        if (m_wm->isRecording())
            m_recording->setText("REC: " + t);
    });
    connect(m_wm, &WindowManager::receptionStatusChanged, this,
            [this](bool on) { m_reception->setText(on ? "Recepción: activa" : "Recepción: detenida"); });
    watchLink();

    if (processes) {
        connect(processes, &ProcessSupervisor::stateChanged, this,
                [this](const QString& name, int state, const QString&) {
                    m_processStates.insert(name, processText(state));
                    QStringList parts;
                    for (auto it = m_processStates.cbegin(); it != m_processStates.cend(); ++it)
                        parts << it.key() + ": " + it.value();
                    parts.sort();
                    m_external->setText("Visores externos: " + parts.join(", "));
                });
    }
}

QLabel* MainShell::addStatus(const QString& initial)
{
    auto* label = new QLabel(initial, this);
    label->setContentsMargins(8, 0, 8, 0);
    statusBar()->addWidget(label);
    return label;
}

void MainShell::watchLink()
{
    SensorManager* manager = m_wm->sensorManager();
    if (!manager)
        return;
    auto show = [this, manager](int state) {
        m_link->setText(QString("COM: %1 %2").arg(manager->currentPort(), linkText(state)));
    };
    connect(manager, &SensorManager::linkStateChanged, this, [show](int state, const QString&) { show(state); });
    show(manager->linkState());
}

void MainShell::showView(WindowManager::View view)
{
    QWidget* page = nullptr;
    QString title;
    if (view == WindowManager::View::Dashboard2D) {
        page = m_wm->widget();
        if (!page)
            page = new Widget(m_wm);
        title = "Gráficas 2D";
    } else {
        page = m_wm->graph3D();
        if (!page)
            page = new Graph3DWindow(m_wm);
        title = "Gráficas 3D";
    }
    if (m_tabs->indexOf(page) < 0) {
        m_tabs->addTab(page, title);
        // La pestaña muestra el título de la vista (p. ej. el CSV en reproducción).
        connect(page, &QWidget::windowTitleChanged, this, [this, page](const QString& t) {
            const int index = m_tabs->indexOf(page);
            if (index >= 0)
                m_tabs->setTabText(index, QString(t).remove("FRECCIA_XAE - "));
        });
    }
    m_tabs->setCurrentWidget(page);
}

int MainShell::viewCount() const
{
    return m_tabs->count();
}

QString MainShell::statusText() const
{
    return QStringList{m_link->text(), m_session->text(), m_recording->text(), m_reception->text(),
                       m_external->text()}.join(" | ");
}
