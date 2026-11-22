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

} // namespace

namespace SerialConfigDialog {

bool run(QWidget* parent, SensorManager* manager)
{
    if (!manager)
        return false;

    QDialog dlg(parent);
    dlg.setWindowTitle("Configurar puerto serie");
    dlg.setModal(true);
    dlg.resize(360, 120);

    auto* cbOS      = new QComboBox(&dlg);
    auto* cbPuertos = new QComboBox(&dlg);
    auto* cbBaud    = new QComboBox(&dlg);
    auto* btns      = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);

    cbOS->addItems({"Linux", "Windows"});

    const QList<int> bauds = {9600, 19200, 38400, 57600, 115200, 230400, 460800};
    for (int b : bauds) cbBaud->addItem(QString::number(b), b);

    auto poblarPuertos = [&](const QString& osName, const QString& preselect) {
        cbPuertos->clear();
        QStringList lista = (osName == "Windows") ? listarPuertosWindows() : listarPuertosLinux();
        cbPuertos->setEditable(true);
        cbPuertos->addItems(lista);
        int idx = lista.indexOf(preselect);
        if (idx >= 0) cbPuertos->setCurrentIndex(idx);
        else if (!preselect.isEmpty()) cbPuertos->setEditText(preselect);
    };

    auto* lay = new QFormLayout(&dlg);
    lay->setContentsMargins(20, 20, 20, 20);
    lay->setSpacing(14);
    lay->addRow("Sistema:", cbOS);
    lay->addRow("Puerto:",  cbPuertos);
    lay->addRow("Baud:",    cbBaud);
    lay->addRow(btns);

    const QString puertoActual = manager->currentPort();
    const int     baudActual   = manager->currentBaud();

#ifdef Q_OS_WIN
    cbOS->setCurrentText("Windows");
#else
    cbOS->setCurrentText("Linux");
#endif

    poblarPuertos(cbOS->currentText(), puertoActual);

    int idxBaud = cbBaud->findData(baudActual);
    cbBaud->setCurrentIndex(idxBaud >= 0 ? idxBaud : cbBaud->findData(115200));

    QObject::connect(cbOS, &QComboBox::currentTextChanged, &dlg, [&](const QString& osName) {
        const QString textoActual = cbPuertos->currentText().trimmed();
        poblarPuertos(osName, textoActual.isEmpty() ? puertoActual : textoActual);
    });

    QObject::connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return false;

    const QString port = cbPuertos->currentText().trimmed();
    const int baud     = cbBaud->currentData().toInt();
    if (port.isEmpty() || baud <= 0) {
        QMessageBox::warning(parent, "Configurar COM", "Selecciona un puerto y un baudrate válido.");
        return false;
    }

    // setSerial emite serialReconfigured: las vistas actualizan sus indicadores.
    const bool ok = manager->setSerial(port, baud);
    if (!ok) {
        QMessageBox::critical(parent, "Puerto serie",
                              "No se pudo abrir el puerto.\n"
#ifdef Q_OS_WIN
                              "Prueba con otro COM o reconecta el dispositivo."
#else
                              "Prueba con otro /dev/* o revisa permisos (grupo dialout/tty)."
#endif
        );
    }
    return ok;
}

} // namespace SerialConfigDialog
