#include "InicioWindow.h"
#include "WindowManager.h"
#include <QCoreApplication>
#include <QDir>
#include <QMessageBox>
#include <QMovie>
#include <QProcess>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QVBoxLayout>
#include <QHBoxLayout>

// Ubicación del visor FRECCIA_XAE (Etapa 1, ARQ-04). Antes solo se buscaba en
// "./Source_Py/dist", relativo al directorio de trabajo; esa ruta se conserva
// como una de las opciones. Etapa 2: la ruta configurada (viewer.path o
// BUHO_VIEWER_PATH) llega de AppConfig.
static QString buscarVisor(const QString& configurado)
{
#ifdef Q_OS_WIN
    const QString nombre = QStringLiteral("FRECCIA_XAE.exe");
#else
    const QString nombre = QStringLiteral("FRECCIA_XAE");
#endif
    const QDir appDir(QCoreApplication::applicationDirPath());
    QStringList candidatos;
    if (!configurado.isEmpty())
        candidatos << configurado;
    candidatos << appDir.filePath(nombre)
               << appDir.filePath("Source_Py/dist/" + nombre)
               << QDir::current().filePath("Source_Py/dist/" + nombre);
#ifdef BUHO_SOURCE_DIR
    candidatos << QStringLiteral(BUHO_SOURCE_DIR "/Source_Py/dist/") + nombre;
#endif
    for (const QString& c : candidatos) {
        if (QFileInfo(c).isFile())
            return QFileInfo(c).absoluteFilePath();
    }
    qDebug() << "[ERROR] No se encontró el visor. Rutas probadas:" << candidatos;
    return {};
}

InicioWindow::InicioWindow(WindowManager* windows, QWidget* parent) : QWidget(parent), m_wm(windows) {
    setWindowTitle("FRECCIA_XAE - Inicio");
    setFixedSize(600, 400);
    setWindowIcon(QIcon(":/assets/logo_xae.png"));

    QLabel* titulo = new QLabel("Bienvenido a la interfaz gráfica del proyecto FRECCIA");
    titulo->setAlignment(Qt::AlignCenter);
    titulo->setStyleSheet("color: white; font-size: 16px; font-weight: bold;");

    QLabel* logo = new QLabel;
    QPixmap logoPixmap(":/assets/logo_xae.png");
    if (!logoPixmap.isNull()) {
        logo->setPixmap(logoPixmap.scaledToHeight(180, Qt::SmoothTransformation));
    } else {
        qDebug() << "Error: No se cargó el logo desde el sistema de archivos.";
    }

    check2D = new QCheckBox("Gráficas  Principales 2D");
    check3D = new QCheckBox("Gráficas Secundarias 3D");
    checkPy = new QCheckBox("Graficas Map - Angulo Ataque");
    connect(check2D, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);
    connect(check3D, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);
    connect(checkPy, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);

    btnIniciar = new QPushButton("Iniciar Simulación");
    btnIniciar->setEnabled(false);
    btnExit = new QPushButton("Exit");
    connect(btnExit, &QPushButton::clicked, this, &QWidget::close);
    connect(btnIniciar, &QPushButton::clicked, this, [=]() {
        const bool abrir2D = check2D->isChecked();
        const bool abrir3D = check3D->isChecked();
        if (checkPy->isChecked()) {
            QString error;
            const QString rutaAbsoluta = buscarVisor(m_wm->config()->viewerPath());
            if (rutaAbsoluta.isEmpty()) {
                error = "No se encontró FRECCIA_XAE. Genere el ejecutable en Source_Py/dist "
                        "o indique su ruta con la variable de entorno BUHO_VIEWER_PATH.";
            } else {
                qDebug() << "[LOG] Intentando ejecutar:" << rutaAbsoluta;
                QProcess* process = new QProcess(m_wm);
                process->setProgram(rutaAbsoluta);
                process->start();
                if (process->waitForStarted()) {
                    qDebug() << "[LOG] Ejecutable FRECCIA_XAE iniciado correctamente";
                    m_wm->setMapProcess(process);
                } else {
                    error = QString("No se pudo iniciar %1: %2").arg(rutaAbsoluta, process->errorString());
                    delete process;
                }
            }
            if (!error.isEmpty()) {
                // Antes el fallo solo quedaba en el log y, con "solo mapa", la
                // aplicación se cerraba sin explicación (UI-03).
                if (!abrir2D && !abrir3D) {
                    QMessageBox::critical(this, "Mapa no disponible", error);
                    return;   // la ventana de inicio sigue abierta
                }
                QMessageBox::warning(this, "Mapa no disponible", error + "\n\nSe abrirán las demás ventanas.");
            }
        }
        emit iniciar(abrir2D, abrir3D);
        close();
    });

    QVBoxLayout* logoLayout = new QVBoxLayout;
    logoLayout->addStretch();
    logoLayout->addWidget(logo, 0, Qt::AlignHCenter);
    logoLayout->addStretch();

    QVBoxLayout* controlesLayout = new QVBoxLayout;
    controlesLayout->addWidget(check2D);
    controlesLayout->addWidget(check3D);
    controlesLayout->addWidget(checkPy); 
    controlesLayout->addSpacing(10);
    controlesLayout->addWidget(btnIniciar);
    controlesLayout->addWidget(btnExit);
    controlesLayout->setAlignment(Qt::AlignVCenter);

    QHBoxLayout* mainLayout = new QHBoxLayout;
    mainLayout->addStretch();
    mainLayout->addLayout(logoLayout);
    mainLayout->addSpacing(40);
    mainLayout->addLayout(controlesLayout);
    mainLayout->addStretch();

    gifLabel = new QLabel;
    gifLabel->setFixedHeight(120);
    gifLabel->setAlignment(Qt::AlignCenter);
    gifLabel->setStyleSheet("background: transparent;");
    QMovie* movie = new QMovie(":/assets/Inicio.gif");
    if (!movie->isValid()) {
        qDebug() << "Error: GIF no válido.";
    } else {
        gifLabel->setMovie(movie);
        movie->start();
    }

    QVBoxLayout* finalLayout = new QVBoxLayout;
    finalLayout->addWidget(titulo);
    finalLayout->addSpacing(30);
    finalLayout->addLayout(mainLayout);
    finalLayout->addSpacing(10);
    finalLayout->addWidget(gifLabel);

    setLayout(finalLayout);

    setupStyle();
}

void InicioWindow::checkSelection() {
    btnIniciar->setEnabled(check2D->isChecked() || check3D->isChecked() || checkPy->isChecked());
}

void InicioWindow::setupStyle() {
    QString style = R"(
        QWidget {
            background-color:rgb(0, 0, 0);
            color: white;
        }
        QPushButton {
            background-color: white;
            color: black;
            border-radius: 6px;
            padding: 8px 16px;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: orange;
            color: black;
        }
        QPushButton#btnExit {
            background-color: red;
            color: white;
        }
        QPushButton#btnExit:hover {
            background-color: darkred;
        }
    )";

    setStyleSheet(style);
    btnExit->setObjectName("btnExit");
}

void InicioWindow::onError() {
    QProcess *process = qobject_cast<QProcess*>(sender());
    if (process) {
        qDebug() << "Error al ejecutar el script Python: " << process->readAllStandardError();
    }
}

void InicioWindow::onFinished(int exitCode, QProcess::ExitStatus exitStatus) {
    qDebug() << "El script Python ha finalizado con código de salida:" << exitCode;
    if (exitStatus == QProcess::CrashExit) {
        qDebug() << "El proceso Python terminó inesperadamente.";
    } else {
        qDebug() << "El proceso Python terminó correctamente.";
    }
}
