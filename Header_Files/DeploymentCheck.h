#ifndef DEPLOYMENTCHECK_H
#define DEPLOYMENTCHECK_H

#include <QString>
#include <QVector>

class AppConfig;

// Autodiagnóstico de la instalación (Etapa 6; Documento 13 §7).
//
// `BUHO_CURRU_XAE_003 --self-test=<archivo>` comprueba, sin abrir ninguna ventana,
// que el paquete está completo en el equipo donde se ejecuta: que las DLL de Qt
// cargan (si no, el proceso ni arranca), el plugin de plataforma, el lector de
// GIF, los recursos compilados, la carpeta de datos, OpenGL, la enumeración de
// puertos serie y los programas externos. Escribe un informe y termina con 0 si
// no falta nada imprescindible. Se usa en la prueba en entorno limpio.
namespace DeploymentCheck {

enum class Status { Ok, Warning, Failed };

// Una comprobación del autodiagnóstico: nombre, resultado y detalle.
struct Item {
    QString name;
    Status status = Status::Ok;
    QString detail;
};

// Necesita una QApplication ya creada.
QVector<Item> run(const AppConfig& config);
bool passed(const QVector<Item>& items);   // ninguno Failed
QString report(const QVector<Item>& items);
// Escribe el informe en `path` (UTF-8). false si no se pudo escribir.
bool writeReport(const QVector<Item>& items, const QString& path);

} // namespace DeploymentCheck

#endif // DEPLOYMENTCHECK_H
