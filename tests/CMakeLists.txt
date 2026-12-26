# Pruebas (Etapa 0: caracterización; Etapa 1: defectos corregidos; Etapa 2:
# arquitectura, hilo de adquisición y enlace serie).
#
# Las pruebas enlazan las MISMAS bibliotecas que la aplicación (buho_core,
# buho_storage, buho_publish, buho_app): no hay copias del código de producción.
# El borde de hardware (SerialReader) se sustituye por un doble que se enlaza en
# lugar del original: las pruebas nunca abren COM3. DataTopic se prueba real en
# 127.0.0.1 con un puerto libre, nunca en el 5000.

find_package(Qt6 REQUIRED COMPONENTS Core Network SerialPort Test)

set(BUHO_ROOT "${PROJECT_SOURCE_DIR}")
set(BUHO_FIXTURES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

# Directorios con las DLL que necesitan las pruebas al ejecutarse en Windows
# (Qt y runtime de MinGW), por si se invoca ctest fuera de los presets.
get_filename_component(BUHO_COMPILER_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/test-results)

function(buho_add_qtest name)
    cmake_parse_arguments(T "" "" "SOURCES;LIBS" ${ARGN})
    add_executable(${name} ${T_SOURCES})
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/support)
    target_link_libraries(${name} PRIVATE Qt6::Test ${T_LIBS})
    target_compile_definitions(${name} PRIVATE BUHO_FIXTURES_DIR="${BUHO_FIXTURES_DIR}")
    buho_enable_warnings(${name})
    # Salida TAP por stdout: en Windows, el formato txt de Qt Test se envía a
    # OutputDebugString cuando el proceso no tiene consola (CI, IDE) y se pierde.
    # El JUnit XML queda en <build>/test-results para publicarlo en la CI.
    add_test(NAME ${name} COMMAND ${name}
        -o -,tap
        -o ${CMAKE_BINARY_DIR}/test-results/${name}.xml,junitxml)
    set_tests_properties(${name} PROPERTIES LABELS "unit")
    if(WIN32 AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.22)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>;PATH=path_list_prepend:${BUHO_COMPILER_BIN_DIR}")
    endif()
endfunction()

# Regla de dependencias del núcleo (ADR-0001).
add_test(NAME core_dependencies
    COMMAND ${CMAKE_COMMAND} -DCORE_DIR=${BUHO_ROOT}/src/core
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_core_dependencies.cmake)
set_tests_properties(core_dependencies PROPERTIES LABELS "architecture")

# "0 singletons" (criterio de la Etapa 2).
add_test(NAME no_singletons
    COMMAND ${CMAKE_COMMAND} "-DSOURCE_DIRS=${BUHO_ROOT}/src;${BUHO_ROOT}/Source_Files;${BUHO_ROOT}/Header_Files"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_no_singletons.cmake)
set_tests_properties(no_singletons PROPERTIES LABELS "architecture")

buho_add_qtest(tst_datacleaner
    SOURCES cpp/tst_datacleaner.cpp
    LIBS buho_core)

# Reglas de calidad configurables y sus propiedades (Etapa 3, ADR-0004).
buho_add_qtest(tst_quality_rules
    SOURCES cpp/tst_quality_rules.cpp
    LIBS buho_core)

buho_add_qtest(tst_parser
    SOURCES cpp/tst_parser.cpp
    LIBS buho_core)

buho_add_qtest(tst_sensordata
    SOURCES cpp/tst_sensordata.cpp
    LIBS buho_core)

buho_add_qtest(tst_rangechecker
    SOURCES cpp/tst_rangechecker.cpp
    LIBS buho_core)

buho_add_qtest(tst_sessionclock
    SOURCES cpp/tst_sessionclock.cpp
    LIBS buho_core)

buho_add_qtest(tst_lineframer
    SOURCES cpp/tst_lineframer.cpp
    LIBS buho_core)

# Búferes de la vista (Etapa 5): memoria acotada, reducción para dibujar que
# conserva los extremos reales y trayectoria 3D incremental (REN-02, REN-03).
buho_add_qtest(tst_view_buffers
    SOURCES cpp/tst_view_buffers.cpp
    LIBS buho_core)
target_compile_definitions(tst_view_buffers PRIVATE BUHO_SOURCE_ROOT="${BUHO_ROOT}")

# Modo vuelo (2026-12-25): fases, estimación de caída y código QR.
buho_add_qtest(tst_flight
    SOURCES cpp/tst_flight.cpp
    LIBS buho_core)

# Contrato de telemetría v1 (COM-03); referencia compartida con la prueba Python.
buho_add_qtest(tst_telemetry_v1
    SOURCES cpp/tst_telemetry_v1.cpp
    LIBS buho_core)

# Supervisor de procesos externos (ADR-0007) con un proceso auxiliar real.
add_executable(buho_process_probe cpp/process_probe.cpp)
target_link_libraries(buho_process_probe PRIVATE buho_process)
buho_enable_warnings(buho_process_probe)

# Registros con rotación (Etapa 7, TC-DIST-07).
buho_add_qtest(tst_logging
    SOURCES cpp/tst_logging.cpp
    LIBS buho_logging)

buho_add_qtest(tst_process_supervisor
    SOURCES cpp/tst_process_supervisor.cpp
    LIBS buho_process)
add_dependencies(tst_process_supervisor buho_process_probe)
target_compile_definitions(tst_process_supervisor PRIVATE BUHO_PROCESS_PROBE="$<TARGET_FILE:buho_process_probe>")

# Configuración por capas (ADR-0008); compara el esquema y defaults.json del repo.
buho_add_qtest(tst_appconfig
    SOURCES cpp/tst_appconfig.cpp
    LIBS buho_core)
target_compile_definitions(tst_appconfig PRIVATE BUHO_SOURCE_DIR="${BUHO_ROOT}")

# SerialReader REAL en un hilo propio, con un puerto que no existe (nunca COM3).
buho_add_qtest(tst_serial_reader
    SOURCES cpp/tst_serial_reader.cpp
    LIBS buho_serial)

buho_add_qtest(tst_persistence
    SOURCES cpp/tst_persistence.cpp
    LIBS buho_storage)

# DataTopic real: escucha en 127.0.0.1 con un puerto libre (BUHO_TOPIC_PORT=0).
buho_add_qtest(tst_datatopic
    SOURCES cpp/tst_datatopic.cpp
    LIBS buho_publish)

# Adquisición real (AcquisitionWorker y su fachada SensorManager) + doble de
# SerialReader (sin puerto serie). Publica en el TelemetryBus, que las pruebas
# observan directamente.
set(BUHO_SENSORMANAGER_WITH_FAKES
    cpp/fakes/FakeSerialReader.cpp
    cpp/fakes/FakeProbes.h
    ${BUHO_ROOT}/Source_Files/AcquisitionWorker.cpp
    ${BUHO_ROOT}/Header_Files/AcquisitionWorker.h
    ${BUHO_ROOT}/Source_Files/SensorManager.cpp
    ${BUHO_ROOT}/Header_Files/SensorManager.h
    ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h)

# El trabajador de adquisición, sin hilos (lógica, persistencia, enlace serie).
buho_add_qtest(tst_acquisition_worker
    SOURCES cpp/tst_acquisition_worker.cpp ${BUHO_SENSORMANAGER_WITH_FAKES}
    LIBS buho_storage Qt6::Network Qt6::SerialPort)
target_include_directories(tst_acquisition_worker PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes ${BUHO_ROOT}/Header_Files)

# La fachada con el hilo de adquisición en marcha (ARQ-01).
buho_add_qtest(tst_acquisition_thread
    SOURCES cpp/tst_acquisition_thread.cpp ${BUHO_SENSORMANAGER_WITH_FAKES}
    LIBS buho_storage Qt6::Network Qt6::SerialPort)
target_include_directories(tst_acquisition_thread PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes ${BUHO_ROOT}/Header_Files)

# Proceso auxiliar que reproduce el ciclo de vida de producción: SensorManager
# arranca su hilo de adquisición y el cierre llega por aboutToQuit (main.cpp).
add_executable(buho_exit_probe cpp/exit_probe.cpp ${BUHO_SENSORMANAGER_WITH_FAKES})
target_include_directories(buho_exit_probe PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/support ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes ${BUHO_ROOT}/Header_Files)
target_link_libraries(buho_exit_probe PRIVATE buho_storage Qt6::Network Qt6::SerialPort)
buho_enable_warnings(buho_exit_probe)

buho_add_qtest(tst_session_exit
    SOURCES cpp/tst_session_exit.cpp
    LIBS buho_core)
add_dependencies(tst_session_exit buho_exit_probe)
target_compile_definitions(tst_session_exit PRIVATE BUHO_EXIT_PROBE="$<TARGET_FILE:buho_exit_probe>")

# Servicios e interfaz reales (buho_app) offscreen, con el doble de SerialReader.
buho_add_qtest(tst_app_services
    SOURCES
        cpp/tst_app_services.cpp
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_app_services PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
set_tests_properties(tst_app_services PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
target_compile_definitions(tst_app_services PRIVATE BUHO_SOURCE_ROOT="${BUHO_ROOT}")

# Lógica de presentación de la ventana 2D, sin interfaz (COD-01).
buho_add_qtest(tst_dashboard_viewmodel
    SOURCES
        cpp/tst_dashboard_viewmodel.cpp
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_dashboard_viewmodel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)

# Golden master de la ventana 2D (COD-01): referencia en fixtures/dashboard_snapshot.txt.
buho_add_qtest(tst_dashboard_snapshot
    SOURCES
        cpp/tst_dashboard_snapshot.cpp
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_dashboard_snapshot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
set_tests_properties(tst_dashboard_snapshot PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# Tiempo de cuadro de la ventana 2D a 50 Hz (opcional: BUHO_GUI_BENCH=1).
buho_add_qtest(tst_gui_frametime
    SOURCES
        cpp/tst_gui_frametime.cpp
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_gui_frametime PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
if(WIN32)
    target_link_libraries(tst_gui_frametime PRIVATE psapi)   # memoria privada del proceso
endif()
set_tests_properties(tst_gui_frametime PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "performance")

# Mapa offline REAL en modo --headless (opcional: BUHO_MAP_SMOKE=1). Sin esa
# variable se omite, como en la CI.
buho_add_qtest(tst_offline_map_smoke
    SOURCES cpp/tst_offline_map_smoke.cpp
    LIBS buho_app)
set_tests_properties(tst_offline_map_smoke PROPERTIES LABELS "integration")

# Herramientas de sesión (Etapa 3): reproceso determinista de una sesión grabada
# por la adquisición real, conversor, exportación y la herramienta buho_data.
buho_add_qtest(tst_session_tools
    SOURCES cpp/tst_session_tools.cpp ${BUHO_SENSORMANAGER_WITH_FAKES}
    LIBS buho_storage Qt6::Network Qt6::SerialPort)
target_include_directories(tst_session_tools PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes ${BUHO_ROOT}/Header_Files)
add_dependencies(tst_session_tools buho_data)
target_compile_definitions(tst_session_tools PRIVATE BUHO_DATA_TOOL="$<TARGET_FILE:buho_data>")

# Sistema de diseño (Etapa 4): contraste WCAG, hoja de estilo, tema guardable,
# centro de notificaciones.
buho_add_qtest(tst_theme
    SOURCES
        cpp/tst_theme.cpp
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_theme PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
set_tests_properties(tst_theme PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
target_compile_definitions(tst_theme PRIVATE BUHO_SOURCE_ROOT="${BUHO_ROOT}")

# Ventana principal y módulos (Etapa 4): tabla de equivalencias, atajos, barra de
# estado, Sesiones, Configuración, Diagnóstico, Visores y Actitud.
buho_add_qtest(tst_main_shell
    SOURCES
        cpp/tst_main_shell.cpp
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_main_shell PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
# Fuentes del sistema para que los tamaños mínimos se midan como en pantalla.
if(WIN32)
    file(TO_CMAKE_PATH "$ENV{WINDIR}/Fonts" BUHO_SYSTEM_FONTS)
    set_tests_properties(tst_main_shell PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=${BUHO_SYSTEM_FONTS}")
elseif(EXISTS "/usr/share/fonts")
    set_tests_properties(tst_main_shell PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=/usr/share/fonts")
else()
    set_tests_properties(tst_main_shell PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# Ventana «Trayectoria 3D y cámaras»: métricas medidas de las cámaras, imagen
# en imagen, coordenadas en metros y trayectoria a pantalla completa. Lo que
# necesita OpenGL (la vista 3D) se omite offscreen.
qt_add_resources(BUHO_TRAJECTORY_RESOURCES ${BUHO_ROOT}/resources.qrc)   # el modelo del cohete
buho_add_qtest(tst_trajectory_window
    SOURCES
        cpp/tst_trajectory_window.cpp
        ${BUHO_TRAJECTORY_RESOURCES}
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_trajectory_window PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
if(WIN32)
    set_tests_properties(tst_trajectory_window PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=${BUHO_SYSTEM_FONTS}")
else()
    set_tests_properties(tst_trajectory_window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# Video con contrapresión (Etapa 5, REN-05): buzón «el último frame gana»; la
# medición con 4 flujos reales de ffmpeg es opcional (BUHO_VIDEO_BENCH=1).
buho_add_qtest(tst_video_mailbox
    SOURCES
        cpp/tst_video_mailbox.cpp
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_video_mailbox PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
if(WIN32)
    target_link_libraries(tst_video_mailbox PRIVATE psapi)
endif()
set_tests_properties(tst_video_mailbox PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "performance")

# Modo vuelo en la aplicación: alarmas, ventanas, informe, vista móvil y órdenes.
buho_add_qtest(tst_flight_app
    SOURCES
        cpp/tst_flight_app.cpp
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_flight_app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
# La traducción compilada (CMakeLists.txt principal, qt_add_lrelease).
target_compile_definitions(tst_flight_app PRIVATE BUHO_ENGLISH_QM="${BUHO_QM}")
add_dependencies(tst_flight_app XAE_003_Telemetry)
if(WIN32)
    set_tests_properties(tst_flight_app PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=${BUHO_SYSTEM_FONTS}")
else()
    set_tests_properties(tst_flight_app PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# Autodiagnóstico de la instalación (Etapa 6): la lógica, con los recursos del
# ejecutable, y el propio XAE_003_Telemetry --self-test del árbol de compilación.
qt_add_resources(BUHO_TEST_RESOURCES ${BUHO_ROOT}/resources.qrc)
buho_add_qtest(tst_deployment_check
    SOURCES
        cpp/tst_deployment_check.cpp
        ${BUHO_TEST_RESOURCES}
        cpp/fakes/FakeSerialReader.cpp
        cpp/fakes/FakeProbes.h
        ${BUHO_ROOT}/src/infrastructure/serial/SerialReader.h
    LIBS buho_app)
target_include_directories(tst_deployment_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
set_tests_properties(tst_deployment_check PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_test(NAME app_self_test
    COMMAND XAE_003_Telemetry --self-test=${CMAKE_BINARY_DIR}/test-results/self-test.txt)
# Con su propia carpeta de datos y sin el archivo de configuración del usuario.
set_tests_properties(app_self_test PROPERTIES LABELS "integration" ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;BUHO_DATA_DIR=${CMAKE_BINARY_DIR}/test-results/self-test-data;BUHO_CONFIG=${CMAKE_BINARY_DIR}/test-results/self-test-config.json")
if(WIN32 AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.22)
    set_tests_properties(app_self_test PROPERTIES ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>;PATH=path_list_prepend:${BUHO_COMPILER_BIN_DIR}")
endif()
