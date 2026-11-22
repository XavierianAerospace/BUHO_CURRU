#include "InicioWindow.h"
#include "WindowManager.h"
#include <QMessageBox>
#include <QMovie>
#include <QDebug>
#include <QVBoxLayout>
#include <QHBoxLayout>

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
    checkMapa = new QCheckBox("Mapa offline 3D (Cesium)");
    checkMapa->setToolTip("Mapa Cesium sin conexión (Source_Files/PyWindow): necesita Python, "
                          "TileServer-GL y un archivo .mbtiles");
    connect(check2D, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);
    connect(check3D, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);
    connect(checkPy, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);
    connect(checkMapa, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);

    btnIniciar = new QPushButton("Iniciar Simulación");
    btnIniciar->setEnabled(false);
    btnExit = new QPushButton("Exit");
    connect(btnExit, &QPushButton::clicked, this, &QWidget::close);
    connect(btnIniciar, &QPushButton::clicked, this, [=]() {
        Seleccion s;
        s.abrir2D = check2D->isChecked();
        s.abrir3D = check3D->isChecked();
        QStringList problemas;
        if (checkPy->isChecked()) {
            s.visor = ExternalViewers::findLegacyViewer(*m_wm->config());
            if (s.visor.isEmpty())
                problemas << "No se encontró FRECCIA_XAE. Genere el ejecutable en Source_Py/dist "
                             "o indique su ruta en la clave viewer.path de la configuración "
                             "(o con la variable BUHO_VIEWER_PATH).";
        }
        if (checkMapa->isChecked()) {
            const ExternalViewers::OfflineMap mapa = ExternalViewers::findOfflineMap(*m_wm->config());
            if (mapa.problem.isEmpty())
                s.mapa = mapa;
            else
                problemas << mapa.problem;
        }
        if (!problemas.isEmpty()) {
            // Antes el fallo solo quedaba en el log y, con "solo mapa", la
            // aplicación se cerraba sin explicación (UI-03).
            if (!s.abrir2D && !s.abrir3D && s.visor.isEmpty() && s.mapa.script.isEmpty()) {
                QMessageBox::critical(this, "Mapa no disponible", problemas.join("\n\n"));
                return;   // la ventana de inicio sigue abierta
            }
            QMessageBox::warning(this, "Mapa no disponible", problemas.join("\n\n") + "\n\nSe abrirá el resto.");
        }
        emit iniciar(s);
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
    controlesLayout->addWidget(checkMapa);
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
    btnIniciar->setEnabled(check2D->isChecked() || check3D->isChecked() || checkPy->isChecked()
                           || checkMapa->isChecked());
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
