#ifndef SERIALREADER_H
#define SERIALREADER_H

#include "core/telemetry/LineFramer.h"

#include <QObject>
#include <QString>
#include <QtSerialPort/QSerialPort>

// Adaptador del puerto serie: abre el puerto (8N1) y entrega una señal por línea
// completa. Solo lectura, salvo que se permitan las órdenes a la aviónica
// (setWritable, commands.enabled).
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
    // Rige desde la próxima apertura.
    void setWritable(bool writable) { writable_ = writable; }
    // false si el puerto no está abierto para escribir o no aceptó los bytes.
    bool write(const QByteArray& bytes);
    QString errorString() const;

signals:
    void dataReceived(const QByteArray& line);
    void lineTooLong(const QByteArray& firstBytes);
    // Lo recibido hasta el primer fin de línea tras abrir: puede estar empezado.
    void partialLine(const QByteArray& bytes);
    // fatal = el puerto ya no sirve (desconexión USB, permiso, no existe) y se cerró.
    void linkError(const QString& message, bool fatal);

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    QSerialPort* port_ = nullptr;
    LineFramer framer_;
    bool writable_ = false;
};

#endif // SERIALREADER_H
