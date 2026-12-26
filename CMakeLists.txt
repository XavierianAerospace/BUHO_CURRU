cmake_minimum_required(VERSION 3.16)
# Versión: 2.0.0, la segunda versión de la aplicación (decisión del equipo,
# 2026-12-03). Va en el ejecutable (QCoreApplication::applicationVersion,
# --self-test), en sus metadatos y en el paquete.
# Nombre (ARQ-10; equipo, 2026-12-06): XAE_003_Telemetry, la aplicación 003
# del Semillero XavierianAerospace (XAE). El ejecutable es XAE_003_Telemetry.exe
# y el visor, XAE_003_Visor. La carpeta de datos sigue siendo
# BUHO_CURRU (%LOCALAPPDATA%\BUHO_CURRU) para no perder sesiones ni configuración.
# Licencia: GPL-3.0-or-later (LICENSE; ADR-0010).
project(BUHO_CURRU VERSION 2.0.0 LANGUAGES CXX)

# Qt 3D se retiró en la Etapa 2 (ARQ-09): estaba requerido y enlazado sin ningún uso.
find_package(Qt6 REQUIRED COMPONENTS
    Charts
    Core
    Gui
    Widgets
    SerialPort
    DataVisualization
    Network
    OpenGL
    OpenGLWidgets
    LinguistTools
)

# Avisos del compilador (COD-10). En la CI se tratan como errores
# (preset ci-windows: BUHO_WARNINGS_AS_ERRORS=ON).
option(BUHO_WARNINGS_AS_ERRORS "Tratar los avisos del compilador como errores" OFF)
function(buho_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
        if(BUHO_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
        if(BUHO_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

# Artefactos reproducibles (Etapa 6; preset win-package): sin la ruta del
# árbol de fuentes en los binarios (__FILE__) y sin marca de tiempo en la
# cabecera PE de los ejecutables (más abajo). El mismo commit da los mismos
# binarios; ver tools/package_windows.ps1.
option(BUHO_REPRODUCIBLE "Compilar sin rutas absolutas ni marcas de tiempo en los binarios" OFF)
if(BUHO_REPRODUCIBLE AND NOT MSVC)
    add_compile_options(-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=)
endif()

find_package(OpenGL REQUIRED)

# Backend de video: ffmpeg.exe (CLI) o libav en proceso (BLD-02).
include(cmake/BuhoFFmpeg.cmake)

qt_standard_project_setup()

# Núcleo (buho_core) y adaptador de persistencia (buho_storage).
add_subdirectory(src)

# Aplicación Qt Widgets (todo salvo main.cpp) como biblioteca, para poder probar
# la interfaz y los servicios offscreen (tests/) con dobles del puerto serie.
add_library(buho_app STATIC
  Source_Files/widget.cpp
  Source_Files/SensorManager.cpp
  Source_Files/AcquisitionWorker.cpp
  Source_Files/Graph3DWindow.cpp
  Source_Files/InicioWindow.cpp
  Source_Files/WindowManager.cpp
  Source_Files/TopToolbar.cpp
  Source_Files/SerialConfigDialog.cpp
  Source_Files/ExternalViewers.cpp
  Source_Files/MainShell.cpp
  Source_Files/ChartPanel.cpp
  Source_Files/DashboardViewModel.cpp
  Source_Files/CameraWidget.cpp
  Source_Files/VideoManager.cpp
  Source_Files/VideoDecoder.cpp
  Source_Files/VideoSubsystem.cpp
  Source_Files/FrameMailbox.cpp
  Source_Files/DeploymentCheck.cpp
  Source_Files/Theme.cpp
  Source_Files/NotificationCenter.cpp
  Source_Files/AlertBanner.cpp
  Source_Files/AppCommands.cpp
  Source_Files/AttitudeView.cpp
  Source_Files/SessionsView.cpp
  Source_Files/SettingsView.cpp
  Source_Files/DiagnosticsView.cpp
  Source_Files/ViewersPanel.cpp
  Source_Files/UiLanguage.cpp
  Source_Files/GeoAxisFormatter.cpp
  Source_Files/FlightMonitor.cpp
  Source_Files/VoiceAnnouncer.cpp
  Source_Files/PreflightChecks.cpp
  Source_Files/FlightView.cpp
  Source_Files/QrLabel.cpp
  Source_Files/FlightReport.cpp
  Source_Files/CompareView.cpp
  Source_Files/PublicView.cpp
  Source_Files/MobileDialog.cpp

  Header_Files/widget.h
  Header_Files/SensorManager.h
  Header_Files/AcquisitionWorker.h
  Header_Files/Graph3DWindow.h
  Header_Files/InicioWindow.h
  Header_Files/WindowManager.h
  Header_Files/TopToolbar.h
  Header_Files/SerialConfigDialog.h
  Header_Files/ExternalViewers.h
  Header_Files/MainShell.h
  Header_Files/ChartPanel.h
  Header_Files/DashboardViewModel.h
  Header_Files/HoverChartView.h
  Header_Files/CameraWidget.h
  Header_Files/VideoManager.h
  Header_Files/VideoDecoder.h
  Header_Files/VideoSubsystem.h
  Header_Files/FrameMailbox.h
  Header_Files/DeploymentCheck.h
  Header_Files/Theme.h
  Header_Files/UiLanguage.h
  Header_Files/GeoAxisFormatter.h
  Header_Files/NotificationCenter.h
  Header_Files/AlertBanner.h
  Header_Files/AppCommands.h
  Header_Files/AttitudeView.h
  Header_Files/SessionsView.h
  Header_Files/SettingsView.h
  Header_Files/DiagnosticsView.h
  Header_Files/ViewersPanel.h
  Header_Files/FlightMonitor.h
  Header_Files/FitScrollArea.h
  Header_Files/VoiceAnnouncer.h
  Header_Files/PreflightChecks.h
  Header_Files/FlightView.h
  Header_Files/QrLabel.h
  Header_Files/FlightReport.h
  Header_Files/CompareView.h
  Header_Files/PublicView.h
  Header_Files/MobileDialog.h
)
target_include_directories(buho_app PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/Header_Files
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
# Raíz del código fuente: último recurso para encontrar el visor
# Source_Py/dist/FRECCIA_XAE.exe al ejecutar desde out/build (solo desarrollo).
# En el paquete no (BUHO_EMBED_SOURCE_DIR=OFF, preset win-package): sería una ruta
# del equipo de compilación dentro del binario y lo haría distinto en cada clon.
option(BUHO_EMBED_SOURCE_DIR "Buscar el visor también en el árbol de fuentes (solo desarrollo)" ON)
if(BUHO_EMBED_SOURCE_DIR)
    target_compile_definitions(buho_app PRIVATE BUHO_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
endif()
target_compile_definitions(buho_app PUBLIC BUHO_VERSION="${PROJECT_VERSION}")
buho_enable_warnings(buho_app)

# Ejecutable: solo la raíz de composición y los recursos.
qt_add_executable(XAE_003_Telemetry Source_Files/main.cpp)
buho_enable_warnings(XAE_003_Telemetry)

# Iconos y GIF compilados en el ejecutable (ARQ-08): ":/assets/...".
qt_add_resources(BUHO_APP_RESOURCES resources.qrc)
target_sources(XAE_003_Telemetry PRIVATE ${BUHO_APP_RESOURCES})

# Interfaz en inglés (ui.language=en). Tras cambiar textos: tools/update_translations.py.
qt_add_lrelease(TS_FILES translations/xae003_en.ts QM_FILES_OUTPUT_VARIABLE BUHO_QM)
qt_add_resources(XAE_003_Telemetry buho_i18n PREFIX "/i18n" BASE ${CMAKE_CURRENT_BINARY_DIR} FILES ${BUHO_QM})

configure_file(
    ${CMAKE_SOURCE_DIR}/assets/logo_xae.png
    ${CMAKE_BINARY_DIR}/assets/logo_xae.png
    COPYONLY
)

configure_file(
    ${CMAKE_SOURCE_DIR}/assets/Inicio.gif
    ${CMAKE_BINARY_DIR}/assets/Inicio.gif
    COPYONLY
)

configure_file(
    ${CMAKE_SOURCE_DIR}/assets/Menu.png
    ${CMAKE_BINARY_DIR}/assets/Menu.png
    COPYONLY
)

file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/assets/model)

# Propiedades del .exe en Windows: producto, empresa (XAE) y versión.
if(WIN32)
    configure_file(packaging/windows/app_version.rc.in ${CMAKE_BINARY_DIR}/app_version.rc @ONLY)
    target_sources(XAE_003_Telemetry PRIVATE ${CMAKE_BINARY_DIR}/app_version.rc)
endif()

set_target_properties(XAE_003_Telemetry PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE   # BLD-04: sin MACOSX_BUNDLE_INFO_PLIST (apuntaba a un archivo que no existe)
)

target_link_libraries(buho_app PUBLIC
    buho_core
    buho_storage
    buho_process
    buho_publish
    Qt::Charts
    Qt::Core
    Qt::Gui
    Qt::Widgets
    Qt::SerialPort
    Qt::DataVisualization
    Qt::Network
    Qt::OpenGL
    Qt::OpenGLWidgets
    OpenGL::GL
)
if(WIN32)
    # Avisos hablados (SAPI) y tono de alarma del modo vuelo.
    target_link_libraries(buho_app PUBLIC ole32 oleaut32 uuid winmm)
endif()

if(BUHO_FFMPEG_TARGET)
    target_link_libraries(buho_app PUBLIC ${BUHO_FFMPEG_TARGET})
    target_compile_definitions(buho_app PRIVATE HAS_FFMPEG)
endif()

# Orden de enlace: la app usa el adaptador de serie, que no declara como
# dependencia para que las pruebas puedan sustituirlo.
target_link_libraries(XAE_003_Telemetry PRIVATE buho_app buho_serial buho_logging)

# Instalación y paquetes (Etapa 6, BLD-01). Antes, install() apuntaba a
# examples/charts/GUI_FRECCIA (copiado de un ejemplo de Qt) y no copiaba
# ninguna dependencia.
if(WIN32)
    if(BUHO_REPRODUCIBLE AND NOT MSVC)
        foreach(t XAE_003_Telemetry buho_data)
            target_link_options(${t} PRIVATE -Wl,--no-insert-timestamp)
        endforeach()
    endif()
    include(cmake/BuhoPackaging.cmake)
endif()

# Pruebas de caracterización (Etapa 0): fijan el comportamiento actual,
# incluidos los defectos medidos en la auditoría. No modifican la aplicación.
option(BUHO_BUILD_TESTS "Compilar las pruebas de caracterización (tests/)" ON)
if(BUHO_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
