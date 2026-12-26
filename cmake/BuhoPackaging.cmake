# Distribución para Windows (Etapa 6; Documento 13; BLD-01, REN-09).
#
#   cmake --preset win-package
#   cmake --build --preset win-package
#   cpack --preset win-package          -> instalador Inno Setup y ZIP portable
#
# o, con todo lo anterior y los hashes: tools/package_windows.ps1.
#
# La instalación ("staging") deja en la raíz el ejecutable, buho_data, las DLL
# de Qt y del runtime de MinGW (windeployqt), los plugins que la aplicación
# usa, los avisos de terceros y el SBOM. Opcionalmente, el visor XAE_003_Visor
# congelado (PyInstaller onedir) en viewers/XAE_003_Visor.
#
# No se incluyen: ffmpeg (cada build tiene su licencia; la aplicación lo busca
# en video.ffmpegPath, FRECCIA_FFMPEG_PATH o el PATH), TileServer-GL ni el MBTiles.
# Con el visor se puede incluir un servidor autónomo para el mapa (PyWindow).
#
# Licencia del proyecto: GPL-3.0-or-later (LICENSE; ADR-0010). El paquete
# lleva LICENSE en la raíz y el instalador la muestra antes de instalar.

option(BUHO_DEPLOY_OPENGL_SW
    "Incluir opengl32sw.dll (OpenGL por software, unos 20 MB) para equipos sin controlador OpenGL 2.1"
    ON)
set(BUHO_VIEWER_DIST_DIR "" CACHE PATH
    "Carpeta onedir de PyInstaller del visor XAE_003_Visor (con XAE_003_Visor.exe); vacía = no se incluye")
set(BUHO_MAP_DIST_DIR "" CACHE PATH "Carpeta onedir del servidor autónomo XAE_003_Map")

# --- Ejecutables -------------------------------------------------------------
install(TARGETS XAE_003_Telemetry buho_data
    RUNTIME DESTINATION .
    BUNDLE DESTINATION .)

# --- Dependencias de Qt y del compilador (windeployqt) --------------------------
# Plugins: platforms/qwindows, styles y solo el lector GIF (Inicio.gif; PNG va en
# QtGui). Fuera: PDF, SVG, el resto de formatos de imagen, TLS (el código C++ no
# usa SSL: el TCP de telemetría es local) y los tipos que no se cargan.
get_target_property(BUHO_QMAKE Qt6::qmake IMPORTED_LOCATION)
get_filename_component(BUHO_QT_BIN "${BUHO_QMAKE}" DIRECTORY)
find_program(BUHO_WINDEPLOYQT windeployqt HINTS "${BUHO_QT_BIN}" NO_DEFAULT_PATH)
if(NOT BUHO_WINDEPLOYQT)
    message(WARNING "No se encontró windeployqt junto a qmake: la instalación no incluirá las DLL de Qt")
endif()
set(BUHO_DEPLOY_OPTIONS
    --release --no-translations --compiler-runtime --no-system-d3d-compiler
    --exclude-plugins qpdf,qsvg,qsvgicon,qtuiotouchplugin,qicns,qico,qjpeg,qtga,qtiff,qwbmp,qwebp
    --skip-plugin-types generic,networkinformation,qmltooling,tls)
if(NOT BUHO_DEPLOY_OPENGL_SW)
    list(APPEND BUHO_DEPLOY_OPTIONS --no-opengl-sw)
endif()
string(REPLACE ";" " " BUHO_DEPLOY_OPTIONS_TEXT "${BUHO_DEPLOY_OPTIONS}")
install(CODE "
    set(prefix \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\")
    if(EXISTS \"${BUHO_WINDEPLOYQT}\")
        foreach(exe XAE_003_Telemetry.exe buho_data.exe)
            execute_process(
                COMMAND \"${BUHO_WINDEPLOYQT}\" ${BUHO_DEPLOY_OPTIONS_TEXT} --dir \"\${prefix}\" \"\${prefix}/\${exe}\"
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE out)
            if(NOT rc EQUAL 0)
                message(FATAL_ERROR \"windeployqt falló con \${exe}: \${out}\")
            endif()
        endforeach()
    endif()
")

# --- Visor XAE_003_Visor congelado (opcional) ------------------------------------
if(BUHO_VIEWER_DIST_DIR)
    if(NOT EXISTS "${BUHO_VIEWER_DIST_DIR}/XAE_003_Visor.exe")
        message(FATAL_ERROR "BUHO_VIEWER_DIST_DIR no contiene XAE_003_Visor.exe: ${BUHO_VIEWER_DIST_DIR}")
    endif()
    install(DIRECTORY "${BUHO_VIEWER_DIST_DIR}/" DESTINATION viewers/XAE_003_Visor)
endif()

# --- Perfiles de configuración (--profile <nombre>) ---------------------------------
# La aplicación los busca en <carpeta del ejecutable>/config/profiles. mision_orbital:
# admite las alturas y velocidades de la misión simulada (tools/serial_simulator.py
# --mission orbital), que con las reglas normales se marcarían inválidas.
install(DIRECTORY "${CMAKE_SOURCE_DIR}/config/profiles/" DESTINATION config/profiles)

# --- Servidor del mapa 3D (PyWindow) -------------------------------------------------
# La aplicación sirve la página Cesium con Waitress. TileServer-GL solo se
# necesita cuando el MBTiles (del Escritorio por defecto) es vectorial.
if(BUHO_MAP_DIST_DIR)
    if(NOT EXISTS "${BUHO_MAP_DIST_DIR}/XAE_003_Map.exe")
        message(FATAL_ERROR "BUHO_MAP_DIST_DIR no contiene XAE_003_Map.exe: ${BUHO_MAP_DIST_DIR}")
    endif()
    install(DIRECTORY "${BUHO_MAP_DIST_DIR}/" DESTINATION PyWindow)
endif()
install(DIRECTORY "${CMAKE_SOURCE_DIR}/Source_Files/PyWindow/" DESTINATION PyWindow
    PATTERN "__pycache__" EXCLUDE
    PATTERN "*.log" EXCLUDE
    PATTERN "maps" EXCLUDE
    PATTERN "client_viewer.py" EXCLUDE
    PATTERN "mapviewer.pyproject*" EXCLUDE
    PATTERN "run_pywindow.sh" EXCLUDE
    PATTERN "start_tileserver.bat" EXCLUDE)

# --- Avisos de terceros y SBOM -----------------------------------------------------
install(FILES "${CMAKE_SOURCE_DIR}/LICENSE" DESTINATION . RENAME LICENSE.txt)
install(FILES "${CMAKE_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" DESTINATION licenses)
# Textos de licencia de lo que despliega windeployqt, tomados de la instalación
# de Qt y del toolchain (THIRD_PARTY_NOTICES.md §1).
# UI-11: traducción de Qt al español (botones estándar de los diálogos). windeployqt
# va con --no-translations, que copiaría todos los idiomas; aquí solo la española.
get_filename_component(BUHO_QT_TRANSLATIONS "${BUHO_QT_BIN}/../translations" ABSOLUTE)
if(EXISTS "${BUHO_QT_TRANSLATIONS}/qtbase_es.qm")
    install(FILES "${BUHO_QT_TRANSLATIONS}/qtbase_es.qm" DESTINATION translations)
else()
    message(WARNING "No está ${BUHO_QT_TRANSLATIONS}/qtbase_es.qm: los botones de Qt saldrán en inglés")
endif()
get_filename_component(BUHO_QT_LICENSES "${BUHO_QT_BIN}/../../../Licenses" ABSOLUTE)
get_filename_component(BUHO_TOOLCHAIN_LICENSES "${CMAKE_CXX_COMPILER}" DIRECTORY)
get_filename_component(BUHO_TOOLCHAIN_LICENSES "${BUHO_TOOLCHAIN_LICENSES}/../licenses" ABSOLUTE)
foreach(spec "${BUHO_QT_LICENSES}/LICENSE|qt"
             "${BUHO_TOOLCHAIN_LICENSES}/gcc/COPYING3|mingw/gcc"
             "${BUHO_TOOLCHAIN_LICENSES}/gcc/COPYING.RUNTIME|mingw/gcc"
             "${BUHO_TOOLCHAIN_LICENSES}/winpthreads/COPYING|mingw/winpthreads")
    string(REPLACE "|" ";" parts "${spec}")
    list(GET parts 0 src)
    list(GET parts 1 dst)
    if(EXISTS "${src}")
        install(FILES "${src}" DESTINATION "licenses/${dst}")
    else()
        message(WARNING "No se encontró ${src}: el paquete no llevará ese texto de licencia")
    endif()
endforeach()
get_property(BUHO_GIT_COMMIT_FOR_PACKAGE GLOBAL PROPERTY BUHO_GIT_COMMIT)
set(BUHO_SBOM_LOCK_ARG "")
if(BUHO_VIEWER_DIST_DIR)
    set(BUHO_SBOM_LOCK_ARG "--python-lock \"${CMAKE_SOURCE_DIR}/Source_Py/requirements.lock.txt\"")
endif()
if(BUHO_MAP_DIST_DIR)
    string(APPEND BUHO_SBOM_LOCK_ARG " --map-lock \"${CMAKE_SOURCE_DIR}/Source_Files/PyWindow/requirements-headless.lock.txt\"")
endif()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    # Inventario de lo que contiene el paquete, con el SHA-256 de cada archivo
    # (CycloneDX 1.5). Se genera sobre la carpeta ya instalada.
    install(CODE "
        execute_process(
            COMMAND \"${Python3_EXECUTABLE}\" \"${CMAKE_SOURCE_DIR}/tools/make_sbom.py\"
                    --root \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\"
                    --version \"${PROJECT_VERSION}\" --commit \"${BUHO_GIT_COMMIT_FOR_PACKAGE}\"
                    --qt-version \"${Qt6_VERSION}\" ${BUHO_SBOM_LOCK_ARG}
                    --out \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/licenses/sbom.cdx.json\"
            RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE out)
        if(NOT rc EQUAL 0)
            message(FATAL_ERROR \"make_sbom.py falló: \${out}\")
        endif()
    ")
else()
    message(WARNING "Sin Python: el paquete no llevará el SBOM (tools/make_sbom.py)")
endif()

# --- CPack: Inno Setup (por usuario, sin administrador) y ZIP --------------------
set(CPACK_PACKAGE_NAME "XAE_003_Telemetry")
set(CPACK_PACKAGE_VENDOR "Semillero XavierianAerospace (XAE)")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "XAE_003_Telemetry: estación de tierra de telemetría, aplicación 003 de XAE")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
# Las instalaciones anteriores (carpeta BUHO_CURRU) se actualizan en su sitio (mismo AppId).
set(CPACK_PACKAGE_INSTALL_DIRECTORY "XAE_003_Telemetry")
set(CPACK_PACKAGE_FILE_NAME "XAE_003_Telemetry-${PROJECT_VERSION}-win64")
set(CPACK_PACKAGE_EXECUTABLES "XAE_003_Telemetry" "XAE_003_Telemetry")
set(CPACK_GENERATOR "INNOSETUP;ZIP")
set(CPACK_VERBATIM_VARIABLES ON)
set(CPACK_STRIP_FILES OFF)
# Inno Setup: instalación por usuario en %LOCALAPPDATA%\Programs (Documento 13
# §4, SEG-12), 64 bits, con la página de la licencia (GPL-3.0-or-later).
set(CPACK_INNOSETUP_ARCHITECTURE "x64")
set(CPACK_INNOSETUP_USE_MODERN_WIZARD ON)
set(CPACK_INNOSETUP_ICON_FILE "${CMAKE_SOURCE_DIR}/assets/logo_xae.ico")
# Inno Setup necesita la extensión .txt para mostrarla como texto.
configure_file("${CMAKE_SOURCE_DIR}/LICENSE" "${CMAKE_BINARY_DIR}/LICENSE.txt" COPYONLY)
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_BINARY_DIR}/LICENSE.txt")
set(CPACK_INNOSETUP_IGNORE_README_PAGE ON)
set(CPACK_INNOSETUP_INSTALL_ROOT "{autopf}")
set(CPACK_INNOSETUP_SETUP_PrivilegesRequired "lowest")
set(CPACK_INNOSETUP_SETUP_AppId "{{9B1F2C64-6E1B-4B57-9B47-3D5E0C3F7A21}")
set(CPACK_INNOSETUP_SETUP_CloseApplications "yes")
set(CPACK_INNOSETUP_SETUP_UninstallDisplayIcon "{app}\\XAE_003_Telemetry.exe")
set(CPACK_INNOSETUP_PROGRAM_MENU_FOLDER "XAE_003_Telemetry")
# Al actualizar, borra lo que dejó una versión anterior (GUI_FRECCIA.exe de la 0.6.0,
# BUHO_CURRU_XAE_003.exe, sus accesos y los visores anteriores): Test_Results R-176.
set(CPACK_INNOSETUP_EXTRA_SCRIPTS "${CMAKE_SOURCE_DIR}/packaging/windows/upgrade.iss")
include(CPack)
