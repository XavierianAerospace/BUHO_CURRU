#ifndef SETTINGSVIEW_H
#define SETTINGSVIEW_H

#include <QJsonObject>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class WindowManager;

// Módulo Configuración (Etapa 4, Documento 8 §5.5): las claves de uso habitual
// sin editar el JSON a mano.
//   - Puerto serie y baudios: se aplican al momento (como «Configurar COM»).
//   - Operador (manifiesto de la sesión siguiente) y tema: al momento.
//   - Umbrales de presión, ventana principal, calibraciones, carpeta de datos y
//     telemetría TCP: al reiniciar (marcados con *).
// «Guardar» escribe solo las claves que cambiaron en el archivo del usuario,
// con la misma validación que al arrancar: un valor fuera de rango no se guarda.
class SettingsView : public QWidget {
    Q_OBJECT

public:
    explicit SettingsView(WindowManager* windows, QWidget* parent = nullptr);

    // Claves modificadas respecto a la configuración vigente ("a.b": valor).
    QJsonObject changedValues() const;
    // Guarda y aplica lo que se pueda en marcha; devuelve false con el motivo en message().
    bool save();
    QString message() const;

    // Controles (pruebas)
    QComboBox* portCombo() const { return m_port; }
    QComboBox* baudCombo() const { return m_baud; }
    QLineEdit* operatorEdit() const { return m_operator; }
    QComboBox* themeCombo() const { return m_theme; }
    QDoubleSpinBox* pressureWarnMin() const { return m_warnMin; }

private:
    void load();

    WindowManager* m_wm = nullptr;
    QComboBox* m_port = nullptr;
    QComboBox* m_baud = nullptr;
    QLineEdit* m_operator = nullptr;
    QComboBox* m_theme = nullptr;
    QComboBox* m_language = nullptr;
    QDoubleSpinBox* m_warnMin = nullptr;
    QDoubleSpinBox* m_warnMax = nullptr;
    QDoubleSpinBox* m_critMin = nullptr;
    QDoubleSpinBox* m_critMax = nullptr;
    QCheckBox* m_shell = nullptr;
    QCheckBox* m_calibration = nullptr;
    QLineEdit* m_dataDir = nullptr;
    QLineEdit* m_bind = nullptr;
    QSpinBox* m_topicPort = nullptr;
    QLabel* m_message = nullptr;
};

#endif // SETTINGSVIEW_H
