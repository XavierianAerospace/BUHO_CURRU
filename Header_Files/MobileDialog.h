#ifndef MOBILEDIALOG_H
#define MOBILEDIALOG_H

#include <QDialog>

class QComboBox;
class QLabel;
class QPushButton;
class QrLabel;
class WindowManager;

// «Vista en el celular»: enciende y apaga el servidor de solo lectura y muestra su
// dirección en un código QR. La vista sigue en marcha al cerrar el diálogo.
class MobileDialog : public QDialog {
    Q_OBJECT

public:
    explicit MobileDialog(WindowManager* windows, QWidget* parent = nullptr);

private:
    void refresh();

    WindowManager* m_wm = nullptr;
    QrLabel* m_qr = nullptr;
    QLabel* m_status = nullptr;
    QComboBox* m_urls = nullptr;
    QPushButton* m_toggle = nullptr;
};

#endif // MOBILEDIALOG_H
