#ifndef SERIALCONFIGDIALOG_H
#define SERIALCONFIGDIALOG_H

#include <QList>
#include <QString>

class QComboBox;

class QWidget;
class SensorManager;

// Diálogo "Configurar COM y Baud" (Etapa 2, ARQ-02).
//
// Antes era un método de la ventana 2D y leía el puerto actual de sus etiquetas:
// desde la ventana 3D la acción del menú no hacía nada. Ahora es independiente,
// toma el puerto y la velocidad actuales de SensorManager y aplica el cambio con
// SensorManager::setSerial (que emite serialReconfigured para las vistas).
namespace SerialConfigDialog {

// Lo que eligió el usuario en el diálogo del puerto serie y si el puerto abrió.
struct Result {
    bool accepted = false;   // el usuario aceptó un puerto y una velocidad válidos
    QString port;
    int baud = 0;
    bool opened = false;     // el puerto abrió (si no, la adquisición lo reintenta)
};

// Puerto serie conectado: nombre (COM5, /dev/ttyUSB0) y texto para mostrar
// («COM5 — USB-SERIAL CH340»). Etapa 4, UI-12.
struct PortEntry {
    QString name;
    QString label;
};
QList<PortEntry> availablePorts();
// Puerto de un cuadro de puertos: el nombre del elegido, o el texto escrito.
QString selectedPort(const QComboBox* combo);

// Muestra el diálogo y aplica la elección con SensorManager::setSerial.
Result run(QWidget* parent, SensorManager* manager);

} // namespace SerialConfigDialog

#endif // SERIALCONFIGDIALOG_H
