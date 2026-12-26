#include "SerialConfigDialog.h"
#include "SensorManager.h"

#include <QCoreApplication>
#include <algorithm>

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QtSerialPort/QSerialPortInfo>

namespace {

// UI-12 (Etapa 4): solo los puertos que existen, con su descripción (antes se
// inventaban /dev/pts/0-31 o COM1-100 y había que elegir el sistema operativo).
// El cuadro es editable: un puerto virtual (com0com, socat) se escribe a mano.
void poblarPuertos(QComboBox* cbPuertos, const QString& preselect)
{
    cbPuertos->clear();
    cbPuertos->setEditable(true);
    for (const SerialConfigDialog::PortEntry& p : SerialConfigDialog::availablePorts())
        cbPuertos->addItem(p.label, p.name);
    const int idx = cbPuertos->findData(preselect);
    if (idx >= 0)
        cbPuertos->setCurrentIndex(idx);
    else if (!preselect.isEmpty())
        cbPuertos->setEditText(preselect);
}

struct Controles {
    QComboBox* puertos = nullptr;
    QComboBox* baud = nullptr;
};

// Formulario con el puerto y la velocidad actuales preseleccionados.
Controles construirFormulario(QDialog& dlg, const QString& puertoActual, int baudActual)
{
    auto* cbPuertos = new QComboBox(&dlg);
    auto* refrescar = new QPushButton(QCoreApplication::translate("SerialConfigDialog", "Actualizar"), &dlg);
    auto* cbBaud    = new QComboBox(&dlg);
    auto* btns      = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    cbPuertos->setAccessibleName(QCoreApplication::translate("SerialConfigDialog", "Puerto serie"));
    cbPuertos->setMinimumContentsLength(28);
    refrescar->setToolTip(QCoreApplication::translate("SerialConfigDialog", "Volver a buscar los puertos conectados"));
    cbBaud->setAccessibleName(QCoreApplication::translate("SerialConfigDialog", "Baudios"));

    const QList<int> bauds = {9600, 19200, 38400, 57600, 115200, 230400, 460800};
    for (int b : bauds) cbBaud->addItem(QString::number(b), b);

    auto* filaPuerto = new QHBoxLayout();
    filaPuerto->addWidget(cbPuertos, 1);
    filaPuerto->addWidget(refrescar);

    auto* lay = new QFormLayout(&dlg);
    lay->setContentsMargins(16, 16, 16, 16);
    lay->setSpacing(12);
    lay->addRow(QCoreApplication::translate("SerialConfigDialog", "Puerto:"), filaPuerto);
    lay->addRow(QCoreApplication::translate("SerialConfigDialog", "Baudios:"), cbBaud);
    lay->addRow(btns);

    poblarPuertos(cbPuertos, puertoActual);
    const int idxBaud = cbBaud->findData(baudActual);
    cbBaud->setCurrentIndex(idxBaud >= 0 ? idxBaud : cbBaud->findData(115200));

    QObject::connect(refrescar, &QPushButton::clicked, &dlg, [cbPuertos, puertoActual]() {
        const QString actual = SerialConfigDialog::selectedPort(cbPuertos);
        poblarPuertos(cbPuertos, actual.isEmpty() ? puertoActual : actual);
    });
    QObject::connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    return {cbPuertos, cbBaud};
}

SerialConfigDialog::Result aplicar(QWidget* parent, SensorManager* manager, const QString& port, int baud)
{
    SerialConfigDialog::Result result;
    if (port.isEmpty() || baud <= 0) {
        QMessageBox::warning(parent, QCoreApplication::translate("SerialConfigDialog", "Configurar COM"), QCoreApplication::translate("SerialConfigDialog", "Selecciona un puerto y un baudrate válido."));
        return result;
    }
    result.accepted = true;
    result.port = port;
    result.baud = baud;

    // setSerial emite serialReconfigured: las vistas actualizan sus indicadores.
    result.opened = manager->setSerial(port, baud);
    if (!result.opened) {
        // Desde la Etapa 2 (COM-05) la adquisición sigue reintentando con este puerto.
        QMessageBox::critical(parent, QCoreApplication::translate("SerialConfigDialog", "Puerto serie"),
                              QCoreApplication::translate("SerialConfigDialog", "No se pudo abrir el puerto. Se seguirá intentando cada pocos segundos.\n") +
#ifdef Q_OS_WIN
                              QCoreApplication::translate("SerialConfigDialog", "Prueba con otro COM o reconecta el dispositivo.")
#else
                              QCoreApplication::translate("SerialConfigDialog", "Prueba con otro /dev/* o revisa permisos (grupo dialout/tty).")
#endif
        );
    }
    return result;
}

} // namespace

namespace SerialConfigDialog {

QList<PortEntry> availablePorts()
{
    QList<PortEntry> out;
    for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
#ifdef Q_OS_WIN
        const QString name = info.portName();
#else
        const QString name = info.systemLocation();
#endif
        QString detail = info.description();
        if (!info.manufacturer().isEmpty() && !detail.contains(info.manufacturer()))
            detail += (detail.isEmpty() ? QString() : QStringLiteral(" · ")) + info.manufacturer();
        out.append({name, detail.isEmpty() ? name : QStringLiteral("%1 — %2").arg(name, detail)});
    }
    std::sort(out.begin(), out.end(), [](const PortEntry& a, const PortEntry& b) { return a.name < b.name; });
    return out;
}

QString selectedPort(const QComboBox* combo)
{
    // Elegido de la lista: el nombre (sin la descripción). Escrito a mano: el texto.
    const int index = combo->findText(combo->currentText());
    if (index >= 0 && combo->itemData(index).isValid())
        return combo->itemData(index).toString();
    return combo->currentText().trimmed();
}

Result run(QWidget* parent, SensorManager* manager)
{
    if (!manager)
        return {};

    QDialog dlg(parent);
    dlg.setWindowTitle(QCoreApplication::translate("SerialConfigDialog", "Configurar puerto serie"));
    dlg.setModal(true);
    dlg.resize(360, 120);
    const Controles c = construirFormulario(dlg, manager->currentPort(), manager->currentBaud());

    if (dlg.exec() != QDialog::Accepted)
        return {};
    return aplicar(parent, manager, selectedPort(c.puertos), c.baud->currentData().toInt());
}

} // namespace SerialConfigDialog
