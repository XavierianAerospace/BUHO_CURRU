#ifndef SERIALCONFIGDIALOG_H
#define SERIALCONFIGDIALOG_H

class QWidget;
class SensorManager;

// Diálogo "Configurar COM y Baud" (Etapa 2, ARQ-02).
//
// Antes era un método de la ventana 2D y leía el puerto actual de sus etiquetas:
// desde la ventana 3D la acción del menú no hacía nada. Ahora es independiente,
// toma el puerto y la velocidad actuales de SensorManager y aplica el cambio con
// SensorManager::setSerial (que emite serialReconfigured para las vistas).
namespace SerialConfigDialog {

// Muestra el diálogo; devuelve true si se aplicó una configuración que abrió el puerto.
bool run(QWidget* parent, SensorManager* manager);

} // namespace SerialConfigDialog

#endif // SERIALCONFIGDIALOG_H
