#ifndef SESSIONSVIEW_H
#define SESSIONSVIEW_H

#include <QWidget>

class QLabel;
class QPushButton;
class QStandardItemModel;
class QTableView;
class WindowManager;

// Módulo Sesiones (Etapa 4, Documento 8 §5.5): las sesiones y grabaciones
// guardadas en la carpeta de datos, con su manifiesto (Etapa 3).
//   - Tabla: inicio, tipo, estado (cerrada o interrumpida), duración, muestras,
//     tamaño y carpeta. Las sesiones de las Etapas 1 y 2 aparecen «sin manifiesto».
//   - Reproducir (lo mismo que «Ver antiguos»), exportar al CSV de 17 columnas,
//     abrir la carpeta; grabar/detener y nueva sesión (con confirmación).
class SessionsView : public QWidget {
    Q_OBJECT

public:
    explicit SessionsView(WindowManager* windows, QWidget* parent = nullptr);

    void reload();
    int rowCount() const;
    QString cell(int row, int column) const;
    void selectRow(int row);
    QString selectedSamplesPath() const;

    bool playSelected();
    bool exportSelected(const QString& outFile);

private:
    void updateButtons();

    WindowManager* m_wm = nullptr;
    QStandardItemModel* m_model = nullptr;
    QTableView* m_table = nullptr;
    QLabel* m_summary = nullptr;
    QPushButton* m_play = nullptr;
    QPushButton* m_export = nullptr;
    QPushButton* m_folder = nullptr;
    QPushButton* m_record = nullptr;
};

#endif // SESSIONSVIEW_H
