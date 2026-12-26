#include "SessionsView.h"

#include "AppCommands.h"
#include "FlightReport.h"
#include "NotificationCenter.h"
#include "SensorManager.h"
#include "WindowManager.h"
#include "infrastructure/storage/DataPaths.h"
#include "infrastructure/storage/SessionTools.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTableView>
#include <QUrl>
#include <QVBoxLayout>

namespace {

enum Column { Start, Kind, State, Duration, Samples, Size, Folder, ColumnCount };

QString duration(const QDateTime& a, const QDateTime& b)
{
    if (!a.isValid() || !b.isValid())
        return QStringLiteral("—");
    const qint64 s = a.secsTo(b);
    return QStringLiteral("%1:%2:%3").arg(s / 3600, 2, 10, QChar('0')).arg((s / 60) % 60, 2, 10, QChar('0'))
        .arg(s % 60, 2, 10, QChar('0'));
}

QString kindName(const QString& kind)
{
    if (kind == QLatin1String("live")) return QCoreApplication::translate("SessionsView", "en vivo");
    if (kind == QLatin1String("converted")) return QCoreApplication::translate("SessionsView", "convertida");
    if (kind == QLatin1String("reprocessed")) return QCoreApplication::translate("SessionsView", "reprocesada");
    return kind;
}

qint64 folderSize(const QString& dir)
{
    qint64 total = 0;
    for (const QFileInfo& f : QDir(dir).entryInfoList(QDir::Files))
        total += f.size();
    return total;
}

} // namespace

SessionsView::SessionsView(WindowManager* windows, QWidget* parent) : QWidget(parent), m_wm(windows)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 12, 12, 12);
    auto* title = new QLabel(QCoreApplication::translate("SessionsView", "Sesiones y grabaciones"), this);
    title->setProperty("role", "title");
    m_summary = new QLabel(this);
    m_summary->setProperty("role", "muted");
    m_summary->setWordWrap(true);

    m_model = new QStandardItemModel(0, ColumnCount, this);
    m_model->setHorizontalHeaderLabels({QCoreApplication::translate("SessionsView", "Inicio (UTC)"), QCoreApplication::translate("SessionsView", "Tipo"), QCoreApplication::translate("SessionsView", "Estado"), QCoreApplication::translate("SessionsView", "Duración"), QCoreApplication::translate("SessionsView", "Muestras"), QCoreApplication::translate("SessionsView", "Tamaño"), QCoreApplication::translate("SessionsView", "Carpeta o archivo")});
    m_table = new QTableView(this);
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->hide();
    m_table->setAccessibleName(QCoreApplication::translate("SessionsView", "Sesiones guardadas"));

    auto* buttons = new QHBoxLayout();
    auto* refresh = new QPushButton(QCoreApplication::translate("SessionsView", "Actualizar"), this);
    m_play = new QPushButton(QCoreApplication::translate("SessionsView", "▶ Reproducir"), this);
    m_play->setProperty("variant", "primary");
    m_play->setToolTip(QCoreApplication::translate("SessionsView", "Reproducir la sesión elegida (como «Ver antiguos», Ctrl+O)"));
    m_export = new QPushButton(QCoreApplication::translate("SessionsView", "Exportar CSV de 17 columnas…"), this);
    m_export->setToolTip(QCoreApplication::translate("SessionsView", "Formato anterior a la Etapa 1 (raw_telemetry.csv), con precisión completa"));
    m_report = new QPushButton(QCoreApplication::translate("SessionsView", "Informe PDF…"), this);
    m_report->setToolTip(QCoreApplication::translate("SessionsView", "Resumen del vuelo con gráficas, máximos y eventos"));
    m_kml = new QPushButton(QCoreApplication::translate("SessionsView", "KML…"), this);
    m_kml->setToolTip(QCoreApplication::translate("SessionsView", "Trayectoria, apogeo y aterrizaje para Google Earth"));
    m_folder = new QPushButton(QCoreApplication::translate("SessionsView", "Abrir carpeta"), this);
    m_recover = new QPushButton(QCoreApplication::translate("SessionsView", "Recuperar"), this);
    m_recover->setToolTip(QCoreApplication::translate("SessionsView", "Sesión interrumpida (cierre inesperado): crea una copia cerrada a partir de su raw.log, "
                          "sin modificar la original"));
    m_record = new QPushButton(this);
    auto* newSession = new QPushButton(QCoreApplication::translate("SessionsView", "Nueva sesión…"), this);
    newSession->setToolTip(QCoreApplication::translate("SessionsView", "Cierra la sesión actual (sus archivos quedan) y empieza otra («Reiniciar»)"));
    for (QPushButton* b : {refresh, m_play, m_report, m_kml, m_export, m_folder, m_recover})
        buttons->addWidget(b);
    buttons->addStretch();
    buttons->addWidget(m_record);
    buttons->addWidget(newSession);

    lay->addWidget(title);
    lay->addWidget(m_summary);
    lay->addLayout(buttons);
    lay->addWidget(m_table, 1);

    connect(refresh, &QPushButton::clicked, this, &SessionsView::reload);
    connect(m_play, &QPushButton::clicked, this, &SessionsView::playSelected);
    connect(m_table, &QTableView::doubleClicked, this, [this] { playSelected(); });
    connect(m_export, &QPushButton::clicked, this, [this] {
        const QFileInfo src(selectedSamplesPath());
        const QString suggested = src.absolutePath() + "/" + QFileInfo(src.absolutePath()).fileName() + "_legacy17.csv";
        const QString out = QFileDialog::getSaveFileName(this, QCoreApplication::translate("SessionsView", "Exportar CSV de 17 columnas"), suggested, QCoreApplication::translate("SessionsView", "CSV (*.csv)"));
        if (!out.isEmpty())
            exportSelected(out);
    });
    for (const bool pdf : {true, false}) {
        connect(pdf ? m_report : m_kml, &QPushButton::clicked, this, [this, pdf] {
            const QFileInfo src(selectedSamplesPath());
            const QString base = src.fileName() == "samples.csv" ? src.absoluteDir().dirName() : src.completeBaseName();
            const QString out = QFileDialog::getSaveFileName(this, pdf ? QCoreApplication::translate("SessionsView", "Guardar informe") : QCoreApplication::translate("SessionsView", "Guardar KML"),
                                                             src.absolutePath() + "/" + base + (pdf ? ".pdf" : ".kml"),
                                                             pdf ? QCoreApplication::translate("SessionsView", "PDF (*.pdf)") : QCoreApplication::translate("SessionsView", "Google Earth (*.kml)"));
            if (!out.isEmpty() && exportFlightSelected(out, pdf))
                QDesktopServices::openUrl(QUrl::fromLocalFile(out));
        });
    }
    connect(m_folder, &QPushButton::clicked, this, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(selectedSamplesPath()).absolutePath()));
    });
    connect(m_record, &QPushButton::clicked, this, [this] { AppCommands::toggleRecording(m_wm); });
    connect(m_recover, &QPushButton::clicked, this, [this] { recoverSelected(); });
    connect(newSession, &QPushButton::clicked, this, [this] {
        if (AppCommands::newSession(this, m_wm))
            reload();
    });
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { updateButtons(); });
    connect(m_wm, &WindowManager::recordingStatusChanged, this, [this](bool) { updateButtons(); reload(); });
    reload();
}

void SessionsView::reload()
{
    m_model->removeRows(0, m_model->rowCount());
    const QLocale locale(QLocale::Spanish);
    int interrupted = 0;
    const QString current = m_wm->sensorManager()
        ? QDir::cleanPath(QFileInfo(m_wm->sensorManager()->sessionDirectory()).absoluteFilePath()) : QString();
    const QFileInfoList sessions =
        QDir(DataPaths::sessionsDir()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
    for (const QFileInfo& dir : sessions) {
        const QString samples = dir.absoluteFilePath() + "/samples.csv";
        if (!QFileInfo::exists(samples))
            continue;
        const QJsonObject m = SessionTools::readManifest(dir.absoluteFilePath());
        QList<QStandardItem*> row;
        for (int c = 0; c < ColumnCount; ++c)
            row << new QStandardItem();
        if (m.isEmpty()) {
            row[Start]->setText(dir.fileName());
            row[Kind]->setText(tr("en vivo"));
            row[State]->setText(tr("sin manifiesto (Etapas 1–2)"));
            row[Duration]->setText("—");
            row[Samples]->setText("—");
        } else {
            const QDateTime start = QDateTime::fromString(m.value("started_utc").toString(), Qt::ISODateWithMs);
            const QDateTime end = QDateTime::fromString(m.value("ended_utc").toString(), Qt::ISODateWithMs);
            const bool closed = m.value("state").toString() == QLatin1String("closed");
            const QString dirPath = QDir::cleanPath(dir.absoluteFilePath());
            const bool live = !closed && !current.isEmpty() && dirPath == current;
            const bool recovered = !closed && !live
                && SessionTools::readManifest(SessionTools::recoveredDir(dirPath)).value("state").toString() == QLatin1String("closed");
            interrupted += closed || live ? 0 : 1;
            if (!closed && !live && !recovered)
                row[Start]->setData(dirPath, Qt::UserRole + 1);   // se puede recuperar
            row[Start]->setText(start.toUTC().toString(tr("yyyy-MM-dd HH:mm:ss")));
            row[Kind]->setText(kindName(m.value("kind").toString()));
            row[State]->setText(closed ? tr("✔ cerrada")
                                : live ? tr("● en curso")
                                : recovered ? tr("▲ interrumpida (recuperada)")
                                            : tr("▲ interrumpida"));
            row[Duration]->setText(closed ? duration(start, end) : QStringLiteral("—"));
            row[Samples]->setText(locale.toString(m.value("counts").toObject().value("samples").toInteger()));
        }
        row[Size]->setText(locale.formattedDataSize(folderSize(dir.absoluteFilePath())));
        row[Folder]->setText(dir.fileName());
        row[Start]->setData(samples, Qt::UserRole);
        m_model->appendRow(row);
    }
    const QFileInfoList recordings =
        QDir(DataPaths::recordingsDir()).entryInfoList({"*.csv"}, QDir::Files, QDir::Name | QDir::Reversed);
    for (const QFileInfo& f : recordings) {
        QList<QStandardItem*> row;
        for (int c = 0; c < ColumnCount; ++c)
            row << new QStandardItem(QStringLiteral("—"));
        row[Start]->setText(f.lastModified().toUTC().toString(tr("yyyy-MM-dd HH:mm:ss")));
        row[Kind]->setText(tr("grabación REC"));
        row[State]->setText(m_wm->isRecording() && f.absoluteFilePath() == QFileInfo(m_wm->archivoGrabacion()).absoluteFilePath()
                                ? tr("● grabando") : tr("✔ cerrada"));
        row[Size]->setText(locale.formattedDataSize(f.size()));
        row[Folder]->setText("recordings/" + f.fileName());
        row[Start]->setData(f.absoluteFilePath(), Qt::UserRole);
        m_model->appendRow(row);
    }
    m_table->resizeColumnsToContents();
    m_summary->setText(tr("%1 elementos en %2.%3").arg(m_model->rowCount())
                           .arg(QDir::toNativeSeparators(DataPaths::dataRoot()))
                           .arg(interrupted ? tr(" %1 sesiones no se cerraron ordenadamente.").arg(interrupted)
                                            : QString()));
    updateButtons();
}

int SessionsView::rowCount() const
{
    return m_model->rowCount();
}

QString SessionsView::cell(int row, int column) const
{
    const QStandardItem* item = m_model->item(row, column);
    return item ? item->text() : QString();
}

void SessionsView::selectRow(int row)
{
    m_table->selectRow(row);
    updateButtons();
}

QString SessionsView::selectedSamplesPath() const
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    return rows.isEmpty() ? QString() : m_model->item(rows.first().row(), Start)->data(Qt::UserRole).toString();
}

bool SessionsView::playSelected()
{
    const QString path = selectedSamplesPath();
    return !path.isEmpty() && AppCommands::openReplayFile(m_wm, path);
}

bool SessionsView::exportSelected(const QString& outFile)
{
    const QString path = selectedSamplesPath();
    if (path.isEmpty())
        return false;
    const SessionTools::Result r = SessionTools::exportLegacy17(path, outFile, false);
    if (r.ok)
        m_wm->notifications()->post(Theme::Level::Ok, tr("Exportación"),
                                    tr("%1 muestras exportadas a %2").arg(r.samples).arg(QDir::toNativeSeparators(outFile)));
    else
        m_wm->notifications()->post(Theme::Level::Warn, tr("Exportación"), r.error);
    return r.ok;
}

bool SessionsView::exportFlightSelected(const QString& outFile, bool pdf)
{
    const QString path = selectedSamplesPath();
    return !path.isEmpty() && FlightReport::exportFlight(m_wm, path, outFile, pdf);
}

bool SessionsView::canRecoverSelected() const
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    return !rows.isEmpty() && !m_model->item(rows.first().row(), Start)->data(Qt::UserRole + 1).toString().isEmpty();
}

bool SessionsView::recoverSelected()
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return false;
    const QString dir = m_model->item(rows.first().row(), Start)->data(Qt::UserRole + 1).toString();
    if (dir.isEmpty())
        return false;
    const SessionTools::Result r = SessionTools::recover(dir);
    if (r.ok)
        m_wm->notifications()->post(Theme::Level::Ok, tr("Sesiones"),
                                    tr("Sesión %1 recuperada: %2 muestras en %3")
                                        .arg(QFileInfo(dir).fileName())
                                        .arg(r.samples)
                                        .arg(QDir::toNativeSeparators(r.output)));
    else
        m_wm->notifications()->post(Theme::Level::Warn, tr("Sesiones"),
                                    tr("No se pudo recuperar %1: %2").arg(QFileInfo(dir).fileName(), r.error));
    reload();
    return r.ok;
}

void SessionsView::updateButtons()
{
    const bool selected = !selectedSamplesPath().isEmpty();
    m_recover->setEnabled(canRecoverSelected());
    m_play->setEnabled(selected);
    m_export->setEnabled(selected);
    m_report->setEnabled(selected);
    m_kml->setEnabled(selected);
    m_folder->setEnabled(selected);
    m_record->setText(m_wm->isRecording() ? tr("■ Detener grabación") : tr("● Grabar"));
    m_record->setProperty("variant", m_wm->isRecording() ? "" : "danger");
    m_record->setEnabled(!m_wm->modoArchivo() || m_wm->isRecording());
    m_record->style()->unpolish(m_record);
    m_record->style()->polish(m_record);
}
