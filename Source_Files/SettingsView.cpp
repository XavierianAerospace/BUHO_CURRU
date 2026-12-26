#include "SettingsView.h"

#include "SerialConfigDialog.h"
#include "WindowManager.h"

#include <QCoreApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

QDoubleSpinBox* hpaBox(QWidget* parent)
{
    auto* b = new QDoubleSpinBox(parent);
    b->setRange(0, 2000);
    b->setDecimals(1);
    b->setSuffix(QCoreApplication::translate("SettingsView", " hPa"));
    return b;
}

} // namespace

SettingsView::SettingsView(WindowManager* windows, QWidget* parent) : QWidget(parent), m_wm(windows)
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto* content = new QWidget(scroll);
    auto* lay = new QVBoxLayout(content);
    lay->setContentsMargins(12, 12, 12, 12);
    auto* title = new QLabel(QCoreApplication::translate("SettingsView", "Configuración"), content);
    title->setProperty("role", "title");
    auto* where = new QLabel(QCoreApplication::translate("SettingsView", "Archivo del usuario: %1. * = se aplica al reiniciar la aplicación.")
                                 .arg(QDir::toNativeSeparators(m_wm->config()->userFile().isEmpty()
                                                                   ? AppConfig::userConfigPath()
                                                                   : m_wm->config()->userFile())),
                             content);
    where->setProperty("role", "muted");
    where->setWordWrap(true);
    lay->addWidget(title);
    lay->addWidget(where);

    // Fuente de datos
    auto* source = new QGroupBox(QCoreApplication::translate("SettingsView", "Fuente: puerto serie"), content);
    auto* sf = new QFormLayout(source);
    m_port = new QComboBox(source);
    m_port->setEditable(true);
    m_port->setAccessibleName(QCoreApplication::translate("SettingsView", "Puerto serie"));
    for (const SerialConfigDialog::PortEntry& p : SerialConfigDialog::availablePorts())
        m_port->addItem(p.label, p.name);
    m_baud = new QComboBox(source);
    m_baud->setAccessibleName(QCoreApplication::translate("SettingsView", "Baudios"));
    for (int b : {9600, 19200, 38400, 57600, 115200, 230400, 460800})
        m_baud->addItem(QString::number(b), b);
    auto* applyPort = new QPushButton(QCoreApplication::translate("SettingsView", "Aplicar puerto"), source);
    applyPort->setToolTip(QCoreApplication::translate("SettingsView", "Abre el puerto ahora y lo guarda para el próximo arranque"));
    auto* portRow = new QHBoxLayout();
    portRow->addWidget(m_port, 1);
    portRow->addWidget(applyPort);
    sf->addRow(QCoreApplication::translate("SettingsView", "Puerto:"), portRow);
    sf->addRow(QCoreApplication::translate("SettingsView", "Baudios:"), m_baud);
    lay->addWidget(source);

    // Sesión e interfaz
    auto* session = new QGroupBox(QCoreApplication::translate("SettingsView", "Sesión e interfaz"), content);
    auto* uf = new QFormLayout(session);
    m_operator = new QLineEdit(session);
    m_operator->setPlaceholderText(QCoreApplication::translate("SettingsView", "Nombre en el manifiesto de cada sesión"));
    m_theme = new QComboBox(session);
    m_theme->addItem(QCoreApplication::translate("SettingsView", "Oscuro (estación de tierra)"), "dark");
    m_theme->addItem(QCoreApplication::translate("SettingsView", "Claro"), "light");
    m_language = new QComboBox(session);
    m_language->addItem(QStringLiteral("Español"), "es");
    m_language->addItem(QStringLiteral("English"), "en");
    m_shell = new QCheckBox(QCoreApplication::translate("SettingsView", "Ventana principal con módulos (ui.shell) *"), session);
    m_calibration = new QCheckBox(QCoreApplication::translate("SettingsView", "Mostrar «Calibrar» en los menús (sin efecto todavía) *"), session);
    uf->addRow(QCoreApplication::translate("SettingsView", "Operador:"), m_operator);
    uf->addRow(QCoreApplication::translate("SettingsView", "Tema:"), m_theme);
    uf->addRow(tr("Idioma: *"), m_language);
    uf->addRow(m_shell);
    uf->addRow(m_calibration);
    lay->addWidget(session);

    // Alertas
    auto* alerts = new QGroupBox(QCoreApplication::translate("SettingsView", "Umbrales de presión del sitio *"), content);
    auto* af = new QFormLayout(alerts);
    m_warnMin = hpaBox(alerts);
    m_warnMax = hpaBox(alerts);
    m_critMin = hpaBox(alerts);
    m_critMax = hpaBox(alerts);
    auto* warnRow = new QHBoxLayout();
    warnRow->addWidget(m_warnMin);
    warnRow->addWidget(new QLabel(tr("a"), alerts));
    warnRow->addWidget(m_warnMax);
    auto* critRow = new QHBoxLayout();
    critRow->addWidget(m_critMin);
    critRow->addWidget(new QLabel(tr("a"), alerts));
    critRow->addWidget(m_critMax);
    af->addRow(QCoreApplication::translate("SettingsView", "Normal (fuera: aviso):"), warnRow);
    af->addRow(QCoreApplication::translate("SettingsView", "Fuera de este rango, crítico:"), critRow);
    lay->addWidget(alerts);

    // Datos y red
    auto* data = new QGroupBox(QCoreApplication::translate("SettingsView", "Datos y telemetría TCP *"), content);
    auto* df = new QFormLayout(data);
    m_dataDir = new QLineEdit(data);
    m_dataDir->setPlaceholderText(QCoreApplication::translate("SettingsView", "Vacío: %LOCALAPPDATA%\\BUHO_CURRU"));
    m_bind = new QLineEdit(data);
    m_bind->setToolTip(QCoreApplication::translate("SettingsView", "Otra dirección distinta de 127.0.0.1 expone la telemetría en la red sin autenticación"));
    m_topicPort = new QSpinBox(data);
    m_topicPort->setRange(0, 65535);
    df->addRow(QCoreApplication::translate("SettingsView", "Carpeta de datos:"), m_dataDir);
    df->addRow(QCoreApplication::translate("SettingsView", "Dirección de escucha:"), m_bind);
    df->addRow(QCoreApplication::translate("SettingsView", "Puerto TCP:"), m_topicPort);
    lay->addWidget(data);

    auto* buttons = new QHBoxLayout();
    auto* saveButton = new QPushButton(QCoreApplication::translate("SettingsView", "Guardar"), content);
    saveButton->setProperty("variant", "primary");
    auto* revert = new QPushButton(QCoreApplication::translate("SettingsView", "Descartar cambios"), content);
    m_message = new QLabel(content);
    m_message->setWordWrap(true);
    buttons->addWidget(saveButton);
    buttons->addWidget(revert);
    buttons->addWidget(m_message, 1);
    lay->addLayout(buttons);
    lay->addStretch();

    scroll->setWidget(content);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(scroll);

    connect(applyPort, &QPushButton::clicked, this, [this] {
        const bool ok = m_wm->aplicarPuertoSerie(SerialConfigDialog::selectedPort(m_port), m_baud->currentData().toInt());
        m_message->setText(ok ? QCoreApplication::translate("SettingsView", "✔ Puerto abierto y guardado")
                              : QCoreApplication::translate("SettingsView", "▲ Guardado; el puerto no abrió y se seguirá intentando"));
    });
    connect(saveButton, &QPushButton::clicked, this, [this] { save(); });
    connect(revert, &QPushButton::clicked, this, [this] { load(); m_message->clear(); });
    load();
}

void SettingsView::load()
{
    const AppConfig& c = *m_wm->config();
    const QString port = m_wm->sensorManager() ? m_wm->sensorManager()->currentPort() : c.serialPort();
    const int index = m_port->findData(port);
    if (index >= 0)
        m_port->setCurrentIndex(index);
    else
        m_port->setEditText(port);
    const int baud = m_wm->sensorManager() ? m_wm->sensorManager()->currentBaud() : c.serialBaud();
    m_baud->setCurrentIndex(std::max(0, m_baud->findData(baud)));
    m_operator->setText(c.sessionOperator());
    m_theme->setCurrentIndex(std::max(0, m_theme->findData(Theme::modeName(m_wm->themeMode()))));
    m_language->setCurrentIndex(std::max(0, m_language->findData(c.uiLanguage())));
    m_shell->setChecked(c.shellEnabled());
    m_calibration->setChecked(c.showCalibration());
    m_warnMin->setValue(c.pressureWarn().first);
    m_warnMax->setValue(c.pressureWarn().second);
    m_critMin->setValue(c.pressureCrit().first);
    m_critMax->setValue(c.pressureCrit().second);
    m_dataDir->setText(c.value("data.dir").toString());
    m_bind->setText(c.topicBind());
    m_topicPort->setValue(c.topicPort());
}

QJsonObject SettingsView::changedValues() const
{
    const AppConfig& c = *m_wm->config();
    QJsonObject out;
    const auto put = [&out, &c](const char* key, const QJsonValue& v) {
        if (c.value(QLatin1String(key)) != v)
            out.insert(QLatin1String(key), v);
    };
    put("session.operator", m_operator->text().trimmed());
    put("ui.theme", m_theme->currentData().toString());
    put("ui.language", m_language->currentData().toString());
    put("ui.shell", m_shell->isChecked());
    put("ui.showCalibration", m_calibration->isChecked());
    put("alerts.pressure.warn", QJsonArray{m_warnMin->value(), m_warnMax->value()});
    put("alerts.pressure.crit", QJsonArray{m_critMin->value(), m_critMax->value()});
    put("data.dir", m_dataDir->text().trimmed());
    put("topic.bind", m_bind->text().trimmed());
    put("topic.port", m_topicPort->value());
    return out;
}

bool SettingsView::save()
{
    const QJsonObject changed = changedValues();
    if (changed.isEmpty()) {
        m_message->setText(tr("Sin cambios"));
        return true;
    }
    QString error;
    if (!m_wm->config()->saveUserValues(changed, &error)) {
        m_message->setText(tr("✖ No se guardó: %1").arg(error));
        m_message->setProperty("level", "crit");
        return false;
    }
    // En marcha: tema y operador (sesión siguiente).
    if (changed.contains("ui.theme"))
        m_wm->setThemeMode(Theme::modeFromName(changed.value("ui.theme").toString()));
    if (changed.contains("session.operator") && m_wm->sensorManager())
        m_wm->sensorManager()->setSessionOperator(changed.value("session.operator").toString());
    QStringList keys = changed.keys();
    m_message->setText(tr("✔ Guardado: %1").arg(keys.join(", ")));
    m_message->setProperty("level", "ok");
    return true;
}

QString SettingsView::message() const
{
    return m_message->text();
}
