#include "InicioWindow.h"
#include "WindowManager.h"
#include <QCoreApplication>
#include <QMessageBox>
#include <QMovie>
#include <QDebug>
#include <QVBoxLayout>
#include <QHBoxLayout>

InicioWindow::InicioWindow(WindowManager* windows, QWidget* parent) : QWidget(parent), m_wm(windows) {
    setWindowTitle(QCoreApplication::translate("InicioWindow", "XAE_003_Telemetry - Inicio"));
    // UI-08 (Etapa 4): sin tamaño fijo en píxeles; el mínimo sale del contenido.
    // Sin setMinimumSize: un mínimo explícito sustituye al del layout y dejaba
    // recortar las opciones y los botones (visto en Windows Sandbox a 125 %).
    setWindowIcon(QIcon(":/assets/logo_xae.png"));

    QLabel* titulo = new QLabel("XAE_003_Telemetry");
    titulo->setAlignment(Qt::AlignCenter);
    titulo->setProperty("role", "title");
    titulo->setWordWrap(true);
    // La aplicación es de XAE y su identificador es 003 (equipo, 2026-12-06).
    QLabel* subtitulo = new QLabel(QCoreApplication::translate("InicioWindow", "Estación de tierra de telemetría · Semillero XavierianAerospace (XAE) · "
                                           "aplicación 003 · versión %1").arg(QCoreApplication::applicationVersion()));
    subtitulo->setObjectName("inicioSubtitulo");
    subtitulo->setAlignment(Qt::AlignCenter);
    subtitulo->setWordWrap(true);

    QLabel* logo = new QLabel;
    QPixmap logoPixmap(":/assets/logo_xae.png");
    if (!logoPixmap.isNull()) {
        logo->setPixmap(logoPixmap.scaledToHeight(180, Qt::SmoothTransformation));
    } else {
        qDebug() << "Error: No se cargó el logo desde el sistema de archivos.";
    }

    // UI-05: nombres de lo que abre cada opción (antes «Graficas Map - Angulo
    // Ataque»).
    check2D = new QCheckBox(QCoreApplication::translate("InicioWindow", "Gráficas principales 2D (Operación)"));
    check3D = new QCheckBox(QCoreApplication::translate("InicioWindow", "Trayectoria 3D y cámaras"));
    // Una opción por ventana (equipo, 2026-12-05): gráficas; trayectoria con las
    // cámaras; mapa 3D (2/3) con el ángulo de ataque (1/3). El mapa 2D no va.
    checkPy = new QCheckBox(QCoreApplication::translate("InicioWindow", "Mapa 3D y ángulo de ataque"));
    checkPy->setToolTip(QCoreApplication::translate("InicioWindow", "Mapa 3D Cesium sin conexión y modelo 3D de actitud del cohete. El mapa necesita "
                        "Python, TileServer-GL y un archivo .mbtiles (claves map.*); sin ellos el visor "
                        "se abre igual y explica qué falta"));
    checkFlight = new QCheckBox(QCoreApplication::translate("InicioWindow", "Modo vuelo (lanzamiento y recuperación)"));
    checkFlight->setToolTip(QCoreApplication::translate("InicioWindow", "Fase del vuelo, altura máxima, velocidades, lista previa al lanzamiento, última posición "
                            "con código QR y estimación de caída"));
    connect(checkFlight, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);
    connect(check2D, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);
    connect(check3D, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);
    connect(checkPy, &QCheckBox::stateChanged, this, &InicioWindow::checkSelection);

    btnIniciar = new QPushButton(QCoreApplication::translate("InicioWindow", "Iniciar adquisición"));   // UI-05: no es una simulación
    btnIniciar->setProperty("variant", "primary");
    btnIniciar->setEnabled(false);
    btnExit = new QPushButton(QCoreApplication::translate("InicioWindow", "Salir"));
    connect(btnExit, &QPushButton::clicked, this, &QWidget::close);
    connect(btnIniciar, &QPushButton::clicked, this, [=]() {
        Seleccion s;
        s.abrir2D = check2D->isChecked();
        s.abrir3D = check3D->isChecked();
        s.abrirVuelo = checkFlight->isChecked();
        QStringList problemas;
        if (checkPy->isChecked()) {
            s.visor = ExternalViewers::findLegacyViewer(*m_wm->config());
            if (s.visor.isEmpty())
                problemas << QCoreApplication::translate("InicioWindow", "No se encontró el visor XAE_003_Visor. Genere el ejecutable en Source_Py/dist "
                             "o indique su ruta en la clave viewer.path de la configuración "
                             "(o con la variable BUHO_VIEWER_PATH).");
        }
        if (!problemas.isEmpty()) {
            // Antes el fallo solo quedaba en el log y, con solo el visor, la
            // aplicación se cerraba sin explicación (UI-03). Si falta el mapa 3D,
            // el visor se abre igual y lo explica en su lugar.
            if (!s.abrir2D && !s.abrir3D && !s.abrirVuelo && s.visor.isEmpty()) {
                QMessageBox::critical(this, QCoreApplication::translate("InicioWindow", "Visor no disponible"), problemas.join("\n\n"));
                return;   // la ventana de inicio sigue abierta
            }
            QMessageBox::warning(this, QCoreApplication::translate("InicioWindow", "Visor no disponible"), problemas.join("\n\n") + QCoreApplication::translate("InicioWindow", "\n\nSe abrirá el resto."));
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
    controlesLayout->addWidget(checkFlight);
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
    gifLabel->setMinimumHeight(80);
    gifLabel->setAlignment(Qt::AlignCenter);
    gifLabel->setProperty("role", "startupAnimation");
    QMovie* movie = new QMovie(":/assets/Inicio.gif");
    if (!movie->isValid()) {
        qDebug() << "Error: GIF no válido.";
    } else {
        gifLabel->setMovie(movie);
        movie->start();
    }

    QVBoxLayout* finalLayout = new QVBoxLayout;
    finalLayout->addWidget(titulo);
    finalLayout->addWidget(subtitulo);
    finalLayout->addSpacing(30);
    finalLayout->addLayout(mainLayout);
    finalLayout->addSpacing(10);
    finalLayout->addWidget(gifLabel);

    setLayout(finalLayout);

    setupStyle();
}

void InicioWindow::checkSelection() {
    btnIniciar->setEnabled(check2D->isChecked() || check3D->isChecked() || checkPy->isChecked()
                           || checkFlight->isChecked());
}

// Etapa 4 (UI-09): los colores y tipos vienen del tema de la aplicación; aquí
// solo se indica el papel de cada botón.
void InicioWindow::setupStyle() {
    btnExit->setObjectName("btnExit");
    btnExit->setProperty("variant", "ghost");
}
