#ifndef COMMANDLINK_H
#define COMMANDLINK_H

#include <QByteArray>
#include <QString>
#include <QStringList>

// Órdenes hacia la aviónica (ICD §2.4, propuesta por confirmar con aviónica).
//
//   orden:      $XAE,<id>,<orden>*<CRC>\r\n        $XAE,7,PING*A1B2
//   respuesta:  #ACK,<id>,<orden>,OK|ERR*<CRC>     #ACK,7,PING,OK*C3D4
// El CRC es telemetryCrc16 de todo lo anterior al asterisco. `id` casa la respuesta
// con su orden: una respuesta tardía o repetida no se toma por otra.
//
// La lista de órdenes es cerrada y no incluye nada que mueva, encienda o despliegue:
// la ignición y la recuperación tienen que ir por un canal con enclavamientos
// físicos, no por el enlace de telemetría.
namespace CommandLink {

struct Reply {
    bool valid = false;     // es una respuesta con su CRC correcto
    int id = 0;
    QString command;
    bool ok = false;
};

QStringList allowed();                                  // PING, CAL_ACC, CAL_GYRO
QByteArray encode(int id, const QString& command);      // vacía si la orden no está permitida
bool isReply(const QByteArray& line);
Reply parseReply(const QByteArray& line);

} // namespace CommandLink

#endif // COMMANDLINK_H
