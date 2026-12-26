#ifndef FLIGHTVIEW_H
#define FLIGHTVIEW_H

#include "FlightMonitor.h"
#include "PreflightChecks.h"

#include <QElapsedTimer>
#include <QWidget>

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QPushButton;
class QrLabel;
class QTimer;
class QVBoxLayout;
class WindowManager;

// Ventana «Modo vuelo» (2026-12-25): lo que hace falta durante un lanzamiento, en
// grande y en un solo sitio.
//   - fase y cronómetro T+, altura, máxima, velocidades, distancia y rumbo;
//   - lista previa al lanzamiento, con las comprobaciones manuales del equipo
//     (flight.checklist);
//   - recuperación: última posición con código QR y estimación de caída;
//   - eventos, y al terminar, informe PDF, KML y comparación.
// Con los datos de FlightMonitor; lo que no se conoce es «—».
class FlightView : public QWidget {
    Q_OBJECT

public:
    explicit FlightView(WindowManager* windows, QWidget* parent = nullptr);

    // Textos mostrados (pruebas).
    QString metric(const QString& name) const;
    QString phaseText() const;
    QString readyText() const;
    QStringList eventLines() const;
    QString qrText() const { return m_qrText; }
    void refresh();
    void setFreeDiskProbe(std::function<double()> probe) { m_freeDiskGb = std::move(probe); }

signals:
    void publicViewRequested();
    void mobileViewRequested();

private:
    struct Card { QString name; QLabel* value; QLabel* detail; QWidget* frame; };

    QWidget* buildHero();
    QWidget* buildCards();
    QWidget* buildChecklist();
    QWidget* buildRecovery();
    QWidget* buildEvents();
    QWidget* buildActions();
    void addCard(const QString& name, class QGridLayout* grid, int row, int column);
    void setCard(const QString& name, const QString& value, const QString& detail = QString());
    void refreshCards();
    void refreshChecklist();
    void refreshRecovery();
    void onFlightEvent(const FlightEvent& event);
    void saveLandingInputs();
    void exportFile(bool pdf);
    PreflightChecks::Inputs gather() const;

    WindowManager* m_wm = nullptr;
    FlightMonitor* m_flight = nullptr;
    QLabel* m_phase = nullptr;
    QLabel* m_clock = nullptr;
    QLabel* m_steps = nullptr;
    QLabel* m_signal = nullptr;
    QVector<Card> m_cards;
    QWidget* m_linkRow = nullptr;
    QLabel* m_ready = nullptr;
    QVBoxLayout* m_checks = nullptr;
    QVector<QLabel*> m_checkLabels;
    QVector<QCheckBox*> m_manual;
    QrLabel* m_qr = nullptr;
    QString m_qrText;
    QLabel* m_position = nullptr;
    QLabel* m_landing = nullptr;
    QPushButton* m_copy = nullptr;
    QDoubleSpinBox* m_wind = nullptr;
    QDoubleSpinBox* m_windFrom = nullptr;
    QDoubleSpinBox* m_descent = nullptr;
    QDoubleSpinBox* m_apogee = nullptr;
    QListWidget* m_events = nullptr;
    QPushButton* m_pad = nullptr;
    QTimer* m_refresh = nullptr;
    QTimer* m_slow = nullptr;
    QTimer* m_save = nullptr;
    int m_samplesThisSecond = 0;
    double m_rateHz = 0;
    std::function<double()> m_freeDiskGb;
};

#endif // FLIGHTVIEW_H
