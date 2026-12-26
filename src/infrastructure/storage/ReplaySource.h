#ifndef REPLAYSOURCE_H
#define REPLAYSOURCE_H

#include "core/telemetry/SensorData.h"
#include "infrastructure/storage/TelemetryCsv.h"

#include <QElapsedTimer>
#include <QObject>
#include <QString>

#include <memory>

class QTimer;

// Fuente de reproducción de una sesión o grabación guardada (Etapa 3, REN-06,
// DAT-16).
//
// Antes «Ver antiguos» leía el archivo entero y publicaba todas sus filas de
// golpe: la interfaz recibía miles de muestras a la vez y se congelaba. Ahora:
//   - el archivo se lee fila a fila (no se carga entero: sirve para horas de datos);
//   - un reloj de reproducción avanza a la velocidad elegida (0,5×, 1×, 10×... o
//     lo más rápido posible) y publica cada fila cuando le toca;
//   - las filas salen en lotes pequeños y, con control de flujo, el siguiente
//     lote espera a que la interfaz confirme el anterior (acknowledge): nunca se
//     acumula una cola y, si la interfaz va lenta, el reloj espera en lugar de
//     saltar.
// El tiempo de cada fila es su t_rx_mono_ns. Los formatos anteriores a la
// Etapa 1 no guardan tiempos ni secuencia: sus filas se reproducen a
// kNominalPeriodNs (5 Hz, el intervalo del simulador), con ese tiempo
// sintetizado en rxMonoNs y el número de fila como seq.
// Vive en el hilo de quien la crea (el de adquisición, en la aplicación).
class ReplaySource : public QObject {
    Q_OBJECT

public:
    static constexpr qint64 kNominalPeriodNs = 200000000;   // 5 Hz
    static constexpr int kBatchRows = 25;                     // filas por lote
    static constexpr int kTickMs = 10;

    explicit ReplaySource(QObject* parent = nullptr);
    ~ReplaySource() override;

    // Abre el archivo y busca su primera fila durante un turno de lectura.
    bool open(const QString& path, QString* error = nullptr);
    void start();
    void stop();

    // Factor de velocidad: 1 = tiempo real; 0 = lo más rápido posible.
    void setSpeed(double factor);
    double speed() const { return m_speed; }
    void setPaused(bool paused);
    bool isPaused() const { return m_paused; }
    bool isActive() const { return m_active; }

    // Con control de flujo, tras cada lote se espera acknowledge(lote).
    void setFlowControl(bool enabled) { m_flowControl = enabled; }
    void acknowledge(quint64 batch);

    QString path() const { return m_path; }
    TelemetryCsv::Format format() const;
    qint64 rowsPublished() const { return m_published; }
    double positionSeconds() const;     // tiempo de reproducción de la última fila publicada
    int percent() const;                // por bytes leídos del archivo
    int skippedLines() const;
    QString error() const;

signals:
    void sampleReady(const SensorData& sample);
    void batchPublished(quint64 batch);
    void finished(qint64 rows);

private:
    void tick();
    void readNext(int& chunksLeft);

    std::unique_ptr<TelemetryCsv::Reader> m_reader;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_wall;
    QString m_path;
    SensorData m_next;
    bool m_hasNext = false;
    bool m_atEnd = false;
    bool m_hasTimes = false;
    qint64 m_nextNs = 0;        // tiempo de reproducción de m_next
    qint64 m_firstNs = 0;
    qint64 m_lastNs = 0;        // de la última fila publicada
    qint64 m_mediaNs = 0;       // reloj de reproducción
    qint64 m_lastWallNs = 0;
    qint64 m_published = 0;
    qint64 m_index = 0;
    quint64 m_batch = 0;
    quint64 m_waitingFor = 0;   // lote sin confirmar (0 = ninguno)
    double m_speed = 0.0;
    bool m_paused = false;
    bool m_active = false;
    bool m_flowControl = false;
};

#endif // REPLAYSOURCE_H
