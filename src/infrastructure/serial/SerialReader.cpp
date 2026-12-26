#include "infrastructure/serial/SerialReader.h"
#include <QtSerialPort/QSerialPortInfo>

SerialReader::SerialReader(QObject* parent)
    : QObject(parent),
      port_(new QSerialPort(this))
{
    connect(port_, &QSerialPort::readyRead, this, &SerialReader::onReadyRead);
    connect(port_, &QSerialPort::errorOccurred, this, &SerialReader::onErrorOccurred);
}

bool SerialReader::start(const QString& portName, int baud) {
    if (port_->isOpen())
        port_->close();

    port_->setPortName(portName);
    port_->setBaudRate(baud);
    port_->setDataBits(QSerialPort::Data8);
    port_->setParity(QSerialPort::NoParity);
    port_->setStopBits(QSerialPort::OneStop);
    port_->setFlowControl(QSerialPort::NoFlowControl);

    if (!port_->open(writable_ ? QIODevice::ReadWrite : QIODevice::ReadOnly)) {
        return false;
    }

    framer_.reset(/*midStream=*/true);
    return true;
}

void SerialReader::stop() {
    if (port_->isOpen())
        port_->close();
}

bool SerialReader::isOpen() const { return port_->isOpen(); }

bool SerialReader::write(const QByteArray& bytes) {
    return port_->isWritable() && port_->write(bytes) == bytes.size();
}

QString SerialReader::errorString() const { return port_->errorString(); }

void SerialReader::onReadyRead() {
    const LineFramer::Result r = framer_.feed(port_->readAll());
    if (!r.partial.isEmpty())
        emit partialLine(r.partial);
    for (const QByteArray& line : r.lines)
        emit dataReceived(line);
    for (const QByteArray& head : r.overlong)
        emit lineTooLong(head);
}

void SerialReader::onErrorOccurred(QSerialPort::SerialPortError error) {
    switch (error) {
    case QSerialPort::NoError:
        return;
    case QSerialPort::ResourceError:          // dispositivo desconectado
    case QSerialPort::DeviceNotFoundError:
    case QSerialPort::PermissionError:
    case QSerialPort::ReadError: {
        const QString message = port_->errorString();   // antes de close(), que lo cambia
        if (port_->isOpen())
            port_->close();
        framer_.reset();
        emit linkError(message, true);
        return;
    }
    default:
        emit linkError(port_->errorString(), false);
        return;
    }
}
