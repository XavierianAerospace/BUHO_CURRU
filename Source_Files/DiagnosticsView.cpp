#include "DiagnosticsView.h"

#include "NotificationCenter.h"
#include "WindowManager.h"
#include "core/bus/TelemetryBus.h"
#include "infrastructure/process/ProcessSupervisor.h"
#include "infrastructure/storage/DataPaths.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

namespace {

QString linkName(int state)
{
    switch (state) {
    case SensorManager::Open:         return QCoreApplication::translate("DiagnosticsView", "✔ abierto");
    case SensorManager::Opening:      return QCoreApplication::translate("DiagnosticsView", "○ abriendo");
    case SensorManager::Reconnecting: return QCoreApplication::translate("DiagnosticsView", "▲ reconectando");
    default:                          return QCoreApplication::translate("DiagnosticsView", "✖ cerrado");
    }
}

QString processName(int state)
{
    switch (state) {
    case ProcessSupervisor::Starting:   return QCoreApplication::translate("DiagnosticsView", "arrancando");
    case ProcessSupervisor::Running:    return QCoreApplication::translate("DiagnosticsView", "✔ en marcha");
    case ProcessSupervisor::Restarting: return QCoreApplication::translate("DiagnosticsView", "▲ reiniciando");
    case ProcessSupervisor::Stopping:   return QCoreApplication::translate("DiagnosticsView", "deteniéndose");
    case ProcessSupervisor::Failed:     return QCoreApplication::translate("DiagnosticsView", "✖ falló");
    default:                            return QCoreApplication::translate("DiagnosticsView", "○ detenido");
    }
}

QTableView* table(QStandardItemModel* model, QWidget* parent)
{
    auto* t = new QTableView(parent);
    t->setModel(model);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setAlternatingRowColors(true);
    t->verticalHeader()->hide();
    t->horizontalHeader()->setStretchLastSection(true);
    return t;
}

} // namespace

DiagnosticsView::DiagnosticsView(WindowManager* windows, ProcessSupervisor* processes, std::function<int()> tcpClients,
                                 QWidget* parent)
    : QWidget(parent), m_wm(windows), m_processes(processes), m_tcpClients(std::move(tcpClients))
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 12, 12, 12);
    auto* title = new QLabel(QCoreApplication::translate("DiagnosticsView", "Diagnóstico"), this);
    title->setProperty("role", "title");
    lay->addWidget(title);

    auto* top = new QHBoxLayout();
    auto* acq = new QGroupBox(QCoreApplication::translate("DiagnosticsView", "Adquisición"), this);
    auto* acqLay = new QVBoxLayout(acq);
    m_acquisition = new QLabel(acq);
    m_acquisition->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_acquisition->setWordWrap(true);
    acqLay->addWidget(m_acquisition);
    auto* tel = new QGroupBox(QCoreApplication::translate("DiagnosticsView", "Telemetría"), this);
    auto* telLay = new QVBoxLayout(tel);
    m_telemetry = new QLabel(tel);
    m_telemetry->setWordWrap(true);
    telLay->addWidget(m_telemetry);
    top->addWidget(acq, 2);
    top->addWidget(tel, 1);
    lay->addLayout(top);

    auto* procBox = new QGroupBox(QCoreApplication::translate("DiagnosticsView", "Procesos externos"), this);
    auto* procLay = new QVBoxLayout(procBox);
    m_processModel = new QStandardItemModel(0, 4, this);
    m_processModel->setHorizontalHeaderLabels({QCoreApplication::translate("DiagnosticsView", "Proceso"), QCoreApplication::translate("DiagnosticsView", "Estado"), QCoreApplication::translate("DiagnosticsView", "Reinicios"), QCoreApplication::translate("DiagnosticsView", "Registro")});
    procLay->addWidget(table(m_processModel, procBox));
    lay->addWidget(procBox, 1);

    auto* noteBox = new QGroupBox(QCoreApplication::translate("DiagnosticsView", "Avisos"), this);
    auto* noteLay = new QVBoxLayout(noteBox);
    m_notificationModel = new QStandardItemModel(0, 6, this);
    m_notificationModel->setHorizontalHeaderLabels({QCoreApplication::translate("DiagnosticsView", "Hora"), QCoreApplication::translate("DiagnosticsView", "Nivel"), QCoreApplication::translate("DiagnosticsView", "Origen"), QCoreApplication::translate("DiagnosticsView", "Mensaje"), QCoreApplication::translate("DiagnosticsView", "Veces"), QCoreApplication::translate("DiagnosticsView", "Estado")});
    auto* ackAll = new QPushButton(QCoreApplication::translate("DiagnosticsView", "Reconocer todo"), noteBox);
    noteLay->addWidget(table(m_notificationModel, noteBox));
    noteLay->addWidget(ackAll, 0, Qt::AlignRight);
    lay->addWidget(noteBox, 2);

    auto* frameBox = new QGroupBox(QCoreApplication::translate("DiagnosticsView", "Última trama"), this);
    auto* frameLay = new QVBoxLayout(frameBox);
    m_lastFrame = new QLabel("—", frameBox);
    m_lastFrame->setProperty("role", "mono");
    m_lastFrame->setWordWrap(true);
    m_lastFrame->setTextInteractionFlags(Qt::TextSelectableByMouse);
    frameLay->addWidget(m_lastFrame);
    lay->addWidget(frameBox);

    connect(ackAll, &QPushButton::clicked, m_wm->notifications(), &NotificationCenter::acknowledgeAll);
    connect(m_wm->notifications(), &NotificationCenter::changed, this, &DiagnosticsView::refresh);
    if (SensorManager* manager = m_wm->sensorManager()) {
        connect(manager->bus(), &TelemetryBus::samplePublished, this, [this](const SensorData& s) {
            ++m_frames;
            m_lastSampleMs = QDateTime::currentMSecsSinceEpoch();
            m_lastSample = s;   // se muestra en refresh(), una vez por segundo
            m_hasSample = true;
        });
        connect(manager, &SensorManager::linkStateChanged, this, [this](int, const QString& detail) {
            m_linkDetail = detail;
        });
        connect(manager, &SensorManager::diagnosticsReady, this,
                [this, manager](quint64 accepted, quint64 discarded, const QString& directory, const QString& error) {
            QStringList lines;
            lines << QCoreApplication::translate("DiagnosticsView", "Puerto: %1 · %2 baudios · %3").arg(manager->currentPort()).arg(manager->currentBaud())
                         .arg(linkName(manager->linkState()));
            if (!m_linkDetail.isEmpty())
                lines << QCoreApplication::translate("DiagnosticsView", "Detalle del enlace: %1").arg(m_linkDetail);
            lines << QCoreApplication::translate("DiagnosticsView", "Recepción: %1%2").arg(m_wm->isReceivingEnabled() ? tr("activa") : QCoreApplication::translate("DiagnosticsView", "en pausa"),
                                                          m_wm->modoArchivo() ? QCoreApplication::translate("DiagnosticsView", " (modo archivo)") : "");
            lines << QCoreApplication::translate("DiagnosticsView", "Líneas aceptadas: %1 · descartadas: %2").arg(accepted).arg(discarded);
            lines << QCoreApplication::translate("DiagnosticsView", "Sesión: %1").arg(directory.isEmpty() ? QCoreApplication::translate("DiagnosticsView", "ninguna abierta")
                                                                          : QDir::toNativeSeparators(directory));
            if (!error.isEmpty())
                lines << QCoreApplication::translate("DiagnosticsView", "Último error: %1").arg(error);
            m_acquisition->setText(lines.join('\n'));
        });
        m_acquisition->setText(QCoreApplication::translate("DiagnosticsView", "Consultando la adquisición…"));
    }
    if (m_processes)
        connect(m_processes, &ProcessSupervisor::stateChanged, this, [this] { refresh(); });
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, [this] {
        m_rate = m_frames;
        m_frames = 0;
        refresh();
    });
    m_timer->start(1000);
    refresh();
}

void DiagnosticsView::refresh()
{
    if (SensorManager* manager = m_wm->sensorManager())
        manager->requestDiagnostics();
    else
        m_acquisition->setText(tr("La adquisición no se ha iniciado."));
    if (m_hasSample)
        m_lastFrame->setText(m_lastSample.serialize());
    const int clients = m_tcpClients ? m_tcpClients() : -1;
    const QString age = m_lastSampleMs < 0 ? QStringLiteral("—")
                                           : QStringLiteral("%1 s").arg(double(QDateTime::currentMSecsSinceEpoch() - m_lastSampleMs) / 1000.0, 0, 'f', 1);
    m_telemetry->setText(tr("Tramas por segundo: %1\nÚltima muestra hace: %2\nClientes TCP: %3")
                             .arg(m_rate).arg(age).arg(clients < 0 ? QStringLiteral("—") : QString::number(clients)));

    m_processModel->removeRows(0, m_processModel->rowCount());
    if (m_processes) {
        for (const QString& name : m_processes->names()) {
            m_processModel->appendRow({new QStandardItem(name), new QStandardItem(processName(m_processes->state(name))),
                                       new QStandardItem(QString::number(m_processes->restartCount(name))),
                                       new QStandardItem(QDir::toNativeSeparators(DataPaths::logsDir() + "/" + name + ".log"))});
        }
    }
    m_notificationModel->removeRows(0, m_notificationModel->rowCount());
    const QList<Notification> all = m_wm->notifications()->all();
    for (auto it = all.crbegin(); it != all.crend(); ++it) {
        const Notification& n = *it;
        m_notificationModel->appendRow({new QStandardItem(n.time.toString("HH:mm:ss")),
                                        new QStandardItem(Theme::levelGlyph(n.level) + " " + Theme::levelName(n.level)),
                                        new QStandardItem(n.source),
                                        new QStandardItem(n.action.isEmpty() ? n.text : n.text + " — " + n.action),
                                        new QStandardItem(QString::number(n.count)),
                                        new QStandardItem(n.acknowledged ? tr("reconocido") : tr("pendiente"))});
    }
}

QString DiagnosticsView::acquisitionText() const
{
    return m_acquisition->text();
}

int DiagnosticsView::notificationRows() const
{
    return m_notificationModel->rowCount();
}

int DiagnosticsView::processRows() const
{
    return m_processModel->rowCount();
}
