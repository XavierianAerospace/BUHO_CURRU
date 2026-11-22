cmake_minimum_required(VERSION 3.16)
project(GUI_FRECCIA LANGUAGES CXX)

if(NOT DEFINED INSTALL_EXAMPLESDIR)
    set(INSTALL_EXAMPLESDIR "examples")
endif()

set(INSTALL_EXAMPLEDIR "${INSTALL_EXAMPLESDIR}/charts/GUI_FRECCIA")

# Qt 3D se retiró en la Etapa 2 (ARQ-09): estaba requerido y enlazado sin ningún uso.
find_package(Qt6 REQUIRED COMPONENTS
    Charts
    Core
    Gui
    Widgets
    SerialPort
    DataVisualization
    Network
    OpenGLWidgets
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

find_package(OpenGL REQUIRED)

# FFmpeg configuration (Manual lookup if PkgConfig fails)
find_package(PkgConfig)
if(PkgConfig_FOUND)
    pkg_check_modules(FFMPEG IMPORTED_TARGET
        libavcodec
        libavformat
        libswscale
        libavutil
    )
    if(FFMPEG_FOUND)
        add_definitions(-DHAS_FFMPEG)
    endif()
endif()

if(NOT FFMPEG_FOUND)
    message(STATUS "FFmpeg not found via PkgConfig, attempting manual search...")

    # Common paths for MinGW/Windows and Linux
    set(FFMPEG_PATHS
        "C:/ffmpeg"
        "C:/ffmpeg/include"
        "/usr/local/include"
        "/usr/include"
        "/usr/include/x86_64-linux-gnu"
    )

    find_path(AVCODEC_INCLUDE_DIR libavcodec/avcodec.h PATHS ${FFMPEG_PATHS})
    find_library(AVCODEC_LIBRARY avcodec PATHS ${FFMPEG_PATHS})
    find_library(AVFORMAT_LIBRARY avformat PATHS ${FFMPEG_PATHS})
    find_library(SWSCALE_LIBRARY swscale PATHS ${FFMPEG_PATHS})
    find_library(AVUTIL_LIBRARY avutil PATHS ${FFMPEG_PATHS})

    if(AVCODEC_INCLUDE_DIR AND AVCODEC_LIBRARY)
        set(FFMPEG_FOUND TRUE)
        add_definitions(-DHAS_FFMPEG)
        add_library(FFMPEG::FFMPEG INTERFACE IMPORTED)
        set_target_properties(FFMPEG::FFMPEG PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${AVCODEC_INCLUDE_DIR}"
            INTERFACE_LINK_LIBRARIES "${AVCODEC_LIBRARY};${AVFORMAT_LIBRARY};${SWSCALE_LIBRARY};${AVUTIL_LIBRARY}"
        )
    endif()
endif()

qt_standard_project_setup()

# Núcleo (buho_core) y adaptador de persistencia (buho_storage).
add_subdirectory(src)

qt_add_executable(GUI_FRECCIA
  Source_Files/main.cpp
  Source_Files/widget.cpp
  Source_Files/SensorManager.cpp
  Source_Files/Graph3DWindow.cpp
  Source_Files/InicioWindow.cpp
  Source_Files/WindowManager.cpp
  Source_Files/TopToolbar.cpp
  Source_Files/CameraWidget.cpp
  Source_Files/VideoManager.cpp
  Source_Files/VideoDecoder.cpp
  Source_Files/VideoSubsystem.cpp

  # Adaptadores que todavía viven en el ejecutable (pasan a bibliotecas al
  # introducir sus puertos).
  src/infrastructure/serial/SerialReader.h
  src/infrastructure/serial/SerialReader.cpp
  src/infrastructure/publish/DataTopic.h
  src/infrastructure/publish/DataTopic.cpp

  Header_Files/widget.h
  Header_Files/SensorManager.h
  Header_Files/Graph3DWindow.h
  Header_Files/InicioWindow.h
  Header_Files/WindowManager.h
  Header_Files/TopToolbar.h
  Header_Files/CameraWidget.h
  Header_Files/VideoManager.h
  Header_Files/VideoDecoder.h
  Header_Files/VideoSubsystem.h
)
target_include_directories(GUI_FRECCIA PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Header_Files
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
buho_enable_warnings(GUI_FRECCIA)

# Iconos y GIF compilados en el ejecutable (ARQ-08): ":/assets/...".
qt_add_resources(GUI_FRECCIA_RESOURCES resources.qrc)
target_sources(GUI_FRECCIA PRIVATE ${GUI_FRECCIA_RESOURCES})

# Raíz del código fuente: último recurso para encontrar el visor
# Source_Py/dist/FRECCIA_XAE.exe al ejecutar desde out/build (solo desarrollo).
target_compile_definitions(GUI_FRECCIA PRIVATE BUHO_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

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

set_target_properties(GUI_FRECCIA PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/apple/Info.cmake.plist"
)

target_link_libraries(GUI_FRECCIA PUBLIC
    buho_core
    buho_storage
    Qt::Charts
    Qt::Core
    Qt::Gui
    Qt::Widgets
    Qt::SerialPort
    Qt::DataVisualization
    Qt::Network
    Qt::OpenGLWidgets
    OpenGL::GL
)

if(FFMPEG_FOUND)
    if(TARGET PkgConfig::FFMPEG)
        target_link_libraries(GUI_FRECCIA PUBLIC PkgConfig::FFMPEG)
    else()
        target_link_libraries(GUI_FRECCIA PUBLIC FFMPEG::FFMPEG)
    endif()
endif()

install(TARGETS GUI_FRECCIA
    RUNTIME DESTINATION "${INSTALL_EXAMPLEDIR}"
    BUNDLE DESTINATION "${INSTALL_EXAMPLEDIR}"
    LIBRARY DESTINATION "${INSTALL_EXAMPLEDIR}"
)

# Pruebas de caracterización (Etapa 0): fijan el comportamiento actual,
# incluidos los defectos medidos en la auditoría. No modifican la aplicación.
option(BUHO_BUILD_TESTS "Compilar las pruebas de caracterización (tests/)" ON)
if(BUHO_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
