// Registro de lo que SensorManager entrega a sus bordes de hardware y red
// (dobles de prueba de DataTopic y SerialReader).
#pragma once

#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

namespace buho_test {

// Cada llamada a DataTopic::publish().
QStringList& publishedPayloads();

// Cada llamada a SerialReader::start(puerto, baudios).
QVector<QPair<QString, int>>& serialStartCalls();

inline void resetProbes()
{
    publishedPayloads().clear();
    serialStartCalls().clear();
}

} // namespace buho_test
