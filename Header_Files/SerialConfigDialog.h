#ifndef SERIALCONFIGDIALOG_H
#define SERIALCONFIGDIALOG_H

#include <QString>

class QWidget;
class SensorManager;

// Diálogo "Configurar COM y Baud" (Etapa 2, ARQ-02).
//
// Antes era un método de la ventana 2D y leía el puerto actual de sus etiquetas:
// desde la ventana 3D la acción del menú no hacía nada. Ahora es independiente,
// toma el puerto y la velocidad actuales de SensorManager y aplica el cambio con
// SensorManager::setSerial (que emite serialReconfigured para las vistas).
namespace SerialConfigDialog {

struct Result {
    bool accepted = false;   // el usuario aceptó un puerto y una velocidad válidos
    QString port;
    int baud = 0;
    bool opened = false;     // el puerto abrió (si no, la adquisición lo reintenta)
};

// Muestra el diálogo y aplica la elección con SensorManager::setSerial.
Result run(QWidget* parent, SensorManager* manager);

} // namespace SerialConfigDialog

#endif // SERIALCONFIGDIALOG_H
