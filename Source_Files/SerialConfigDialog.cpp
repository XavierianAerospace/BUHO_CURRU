#include "SerialConfigDialog.h"
#include "SensorManager.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QMessageBox>
#include <QtSerialPort/QSerialPortInfo>

namespace {

QStringList listarPuertosLinux()
{
    QStringList out;
    const auto infos = QSerialPortInfo::availablePorts();
    for (const auto& info : infos) out << info.systemLocation();
    for (int i = 0; i < 32; ++i) out << QString("/dev/pts/%1").arg(i);
    out.removeDuplicates();
    out.sort();
    return out;
}

QStringList listarPuertosWindows()
{
    QStringList out;
    const auto infos = QSerialPortInfo::availablePorts();
    for (const auto& info : infos) out << info.portName();
    if (out.isEmpty()) {
        for (int i = 1; i <= 100; ++i) out << QString("COM%1").arg(i);
    }
    out.removeDuplicates();
    out.sort();
    return out;
}

void poblarPuertos(QComboBox* cbPuertos, const QString& osName, const QString& preselect)
{
    cbPuertos->clear();
    const QStringList lista = (osName == "Windows") ? listarPuertosWindows() : listarPuertosLinux();
    cbPuertos->setEditable(true);
    cbPuertos->addItems(lista);
    const int idx = lista.indexOf(preselect);
    if (idx >= 0) cbPuertos->setCurrentIndex(idx);
    else if (!preselect.isEmpty()) cbPuertos->setEditText(preselect);
}

struct Controles {
    QComboBox* puertos = nullptr;
    QComboBox* baud = nullptr;
};

// Formulario con el puerto y la velocidad actuales preseleccionados.
Controles construirFormulario(QDialog& dlg, const QString& puertoActual, int baudActual)
{
    auto* cbOS      = new QComboBox(&dlg);
    auto* cbPuertos = new QComboBox(&dlg);
    auto* cbBaud    = new QComboBox(&dlg);
    auto* btns      = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);

    cbOS->addItems({"Linux", "Windows"});
    const QList<int> bauds = {9600, 19200, 38400, 57600, 115200, 230400, 460800};
    for (int b : bauds) cbBaud->addItem(QString::number(b), b);

    auto* lay = new QFormLayout(&dlg);
    lay->setContentsMargins(20, 20, 20, 20);
    lay->setSpacing(14);
    lay->addRow("Sistema:", cbOS);
    lay->addRow("Puerto:",  cbPuertos);
    lay->addRow("Baud:",    cbBaud);
    lay->addRow(btns);

#ifdef Q_OS_WIN
    cbOS->setCurrentText("Windows");
#else
    cbOS->setCurrentText("Linux");
#endif
    poblarPuertos(cbPuertos, cbOS->currentText(), puertoActual);

    const int idxBaud = cbBaud->findData(baudActual);
    cbBaud->setCurrentIndex(idxBaud >= 0 ? idxBaud : cbBaud->findData(115200));

    QObject::connect(cbOS, &QComboBox::currentTextChanged, &dlg,
                     [cbPuertos, puertoActual](const QString& osName) {
        const QString textoActual = cbPuertos->currentText().trimmed();
        poblarPuertos(cbPuertos, osName, textoActual.isEmpty() ? puertoActual : textoActual);
    });
    QObject::connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    return {cbPuertos, cbBaud};
}

SerialConfigDialog::Result aplicar(QWidget* parent, SensorManager* manager, const QString& port, int baud)
{
    SerialConfigDialog::Result result;
    if (port.isEmpty() || baud <= 0) {
        QMessageBox::warning(parent, "Configurar COM", "Selecciona un puerto y un baudrate válido.");
        return result;
    }
    result.accepted = true;
    result.port = port;
    result.baud = baud;

    // setSerial emite serialReconfigured: las vistas actualizan sus indicadores.
    result.opened = manager->setSerial(port, baud);
    if (!result.opened) {
        // Desde la Etapa 2 (COM-05) la adquisición sigue reintentando con este puerto.
        QMessageBox::critical(parent, "Puerto serie",
                              "No se pudo abrir el puerto. Se seguirá intentando cada pocos segundos.\n"
#ifdef Q_OS_WIN
                              "Prueba con otro COM o reconecta el dispositivo."
#else
                              "Prueba con otro /dev/* o revisa permisos (grupo dialout/tty)."
#endif
        );
    }
    return result;
}

} // namespace

namespace SerialConfigDialog {

Result run(QWidget* parent, SensorManager* manager)
{
    if (!manager)
        return {};

    QDialog dlg(parent);
    dlg.setWindowTitle("Configurar puerto serie");
    dlg.setModal(true);
    dlg.resize(360, 120);
    const Controles c = construirFormulario(dlg, manager->currentPort(), manager->currentBaud());

    if (dlg.exec() != QDialog::Accepted)
        return {};
    return aplicar(parent, manager, c.puertos->currentText().trimmed(), c.baud->currentData().toInt());
}

} // namespace SerialConfigDialog
