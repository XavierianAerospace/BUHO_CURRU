// Doble de prueba de DataTopic (Source_Files/data/DataTopic.cpp).
// Implementa la MISMA interfaz (Header_Files/data/DataTopic.h) sin abrir el
// servidor TCP en 0.0.0.0:5000: registra cada publicación para inspeccionarla.
#include "infrastructure/publish/DataTopic.h"
#include "FakeProbes.h"

namespace buho_test {
QStringList& publishedPayloads()
{
    static QStringList payloads;
    return payloads;
}
} // namespace buho_test

DataTopic* DataTopic::m_instance = nullptr;

DataTopic* DataTopic::instance()
{
    if (!m_instance)
        m_instance = new DataTopic();
    return m_instance;
}

DataTopic::DataTopic(QObject* parent) : QObject(parent), m_tcpServer(nullptr) {}

DataTopic::~DataTopic() = default;

void DataTopic::publish(const QString& data)
{
    buho_test::publishedPayloads().append(data);
    emit dataPublished(data);
}

void DataTopic::onNewConnection() {}

void DataTopic::onClientDisconnected() {}

QHostAddress DataTopic::configuredAddress() { return QHostAddress(QHostAddress::LocalHost); }

quint16 DataTopic::configuredPort() { return 0; }

bool DataTopic::isListening() const { return false; }

QHostAddress DataTopic::serverAddress() const { return {}; }

quint16 DataTopic::serverPort() const { return 0; }

int DataTopic::clientCount() const { return 0; }
