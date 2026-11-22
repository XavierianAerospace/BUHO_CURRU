#ifndef SERIALREADER_H
#define SERIALREADER_H

#include "core/telemetry/LineFramer.h"

#include <QObject>
#include <QString>
#include <QtSerialPort/QSerialPort>

// Adaptador del puerto serie: abre el puerto (8N1, solo lectura) y entrega una
// señal por línea completa.
//
// Etapa 2:
//   - COM-13: las líneas de más de 1 KB se descartan y se cuentan (LineFramer);
//     sus primeros bytes se entregan en lineTooLong para la bitácora cruda.
//   - COM-05: los errores del puerto (dispositivo desconectado, permiso...) se
//     notifican con linkError; quien lo usa decide la reconexión.
class SerialReader : public QObject {
    Q_OBJECT
public:
    explicit SerialReader(QObject* parent = nullptr);

    bool start(const QString& portName, int baud = 115200);

    bool start(const QString& portName) { return start(portName, 115200); }

    // Cierra el puerto si está abierto
    void stop();

    bool isOpen() const;
    QString errorString() const;

signals:
    void dataReceived(const QByteArray& line);
    void lineTooLong(const QByteArray& firstBytes);
    // fatal = el puerto ya no sirve (desconexión USB, permiso, no existe) y se cerró.
    void linkError(const QString& message, bool fatal);

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    QSerialPort* port_ = nullptr;
    LineFramer framer_;
};

#endif // SERIALREADER_H
