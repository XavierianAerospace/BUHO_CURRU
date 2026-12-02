#ifndef DIAGNOSTICSVIEW_H
#define DIAGNOSTICSVIEW_H

#include "core/telemetry/SensorData.h"

#include <QWidget>

#include <functional>

class ProcessSupervisor;
class QLabel;
class QStandardItemModel;
class QTimer;
class WindowManager;

// Módulo Diagnóstico (Etapa 4, Documento 8 §5.5; UI-02).
//   - Adquisición: puerto, estado del enlace y detalle, líneas aceptadas y
//     descartadas, sesión abierta, último error.
//   - Telemetría: tramas por segundo, edad de la última muestra, clientes TCP.
//   - Procesos externos: estado, reinicios y archivo de registro.
//   - Avisos: historial del centro de notificaciones, con «Reconocer todo».
//   - Última trama recibida (texto publicado por TCP).
// Se actualiza cada segundo.
class DiagnosticsView : public QWidget {
    Q_OBJECT

public:
    DiagnosticsView(WindowManager* windows, ProcessSupervisor* processes, std::function<int()> tcpClients,
                    QWidget* parent = nullptr);

    void refresh();
    QString acquisitionText() const;          // pruebas
    int notificationRows() const;
    int processRows() const;

private:
    WindowManager* m_wm = nullptr;
    ProcessSupervisor* m_processes = nullptr;
    std::function<int()> m_tcpClients;
    QLabel* m_acquisition = nullptr;
    QLabel* m_telemetry = nullptr;
    QLabel* m_lastFrame = nullptr;
    QStandardItemModel* m_processModel = nullptr;
    QStandardItemModel* m_notificationModel = nullptr;
    QTimer* m_timer = nullptr;
    int m_frames = 0;
    int m_rate = 0;
    qint64 m_lastSampleMs = -1;
    QString m_linkDetail;
    SensorData m_lastSample;
    bool m_hasSample = false;
};

#endif // DIAGNOSTICSVIEW_H
