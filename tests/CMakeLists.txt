# Pruebas de caracterización (Etapa 0, hallazgo PRU-01).
#
# Compilan el código de producción SIN MODIFICARLO y fijan su comportamiento
# actual, incluidos los defectos medidos en la auditoría (E1–E8). Cuando la
# Etapa 1 corrija un defecto, la prueba correspondiente se invierte en el mismo
# cambio: así ninguna corrección pasa sin evidencia.
#
# Las únicas piezas sustituidas son los bordes de hardware y red de
# SensorManager (DataTopic y SerialReader), mediante dobles de prueba que se
# enlazan en lugar de los originales: las pruebas nunca abren COM3 ni el
# puerto TCP 5000.

find_package(Qt6 REQUIRED COMPONENTS Core Network SerialPort Test)

set(BUHO_ROOT "${PROJECT_SOURCE_DIR}")
set(BUHO_FIXTURES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

# Código de producción bajo prueba (capa de datos).
add_library(buho_data_under_test STATIC
    ${BUHO_ROOT}/Source_Files/data/DataCleaner.cpp
    ${BUHO_ROOT}/Source_Files/data/DataPaths.cpp
    ${BUHO_ROOT}/Source_Files/data/SessionWriter.cpp
    ${BUHO_ROOT}/Source_Files/data/TelemetryCsv.cpp
    ${BUHO_ROOT}/Source_Files/data/TelemetryParser.cpp
    ${BUHO_ROOT}/Header_Files/data/DataCleaner.h
    ${BUHO_ROOT}/Header_Files/data/DataPaths.h
    ${BUHO_ROOT}/Header_Files/data/SessionWriter.h
    ${BUHO_ROOT}/Header_Files/data/TelemetryCsv.h
    ${BUHO_ROOT}/Header_Files/data/TelemetryParser.h
    ${BUHO_ROOT}/Header_Files/data/SensorData.h
)
target_include_directories(buho_data_under_test PUBLIC
    ${BUHO_ROOT}/Header_Files
    ${BUHO_ROOT}/Header_Files/data
)
target_link_libraries(buho_data_under_test PUBLIC Qt6::Core)
target_compile_features(buho_data_under_test PUBLIC cxx_std_17)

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
    # Salida TAP por stdout: en Windows, el formato txt de Qt Test se envía a
    # OutputDebugString cuando el proceso no tiene consola (CI, IDE) y se pierde.
    # El JUnit XML queda en <build>/test-results para publicarlo en la CI.
    add_test(NAME ${name} COMMAND ${name}
        -o -,tap
        -o ${CMAKE_BINARY_DIR}/test-results/${name}.xml,junitxml)
    set_tests_properties(${name} PROPERTIES LABELS "characterization")
    if(WIN32 AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.22)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>;PATH=path_list_prepend:${BUHO_COMPILER_BIN_DIR}")
    endif()
endfunction()

buho_add_qtest(tst_datacleaner
    SOURCES cpp/tst_datacleaner.cpp
    LIBS buho_data_under_test)

buho_add_qtest(tst_persistence
    SOURCES cpp/tst_persistence.cpp
    LIBS buho_data_under_test)

buho_add_qtest(tst_sensordata
    SOURCES cpp/tst_sensordata.cpp
    LIBS buho_data_under_test)

buho_add_qtest(tst_rangechecker
    SOURCES cpp/tst_rangechecker.cpp ${BUHO_ROOT}/Header_Files/data/RangeChecker.h
    LIBS buho_data_under_test)

buho_add_qtest(tst_parser
    SOURCES cpp/tst_parser.cpp
    LIBS buho_data_under_test)

# DataTopic real: escucha en 127.0.0.1 con un puerto libre (BUHO_TOPIC_PORT=0).
buho_add_qtest(tst_datatopic
    SOURCES
        cpp/tst_datatopic.cpp
        ${BUHO_ROOT}/Source_Files/data/DataTopic.cpp
        ${BUHO_ROOT}/Header_Files/data/DataTopic.h
    LIBS Qt6::Network)
target_include_directories(tst_datatopic PRIVATE ${BUHO_ROOT}/Header_Files/data)

# SensorManager real + dobles de DataTopic y SerialReader (sin red ni puerto serie).
set(BUHO_SENSORMANAGER_WITH_FAKES
    cpp/fakes/FakeDataTopic.cpp
    cpp/fakes/FakeSerialReader.cpp
    cpp/fakes/FakeProbes.h
    ${BUHO_ROOT}/Source_Files/SensorManager.cpp
    ${BUHO_ROOT}/Header_Files/SensorManager.h
    ${BUHO_ROOT}/Header_Files/SerialReader.h
    ${BUHO_ROOT}/Header_Files/data/DataTopic.h)

buho_add_qtest(tst_sensormanager
    SOURCES cpp/tst_sensormanager.cpp ${BUHO_SENSORMANAGER_WITH_FAKES}
    LIBS buho_data_under_test Qt6::Network Qt6::SerialPort)
target_include_directories(tst_sensormanager PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)

# Proceso auxiliar que reproduce el ciclo de vida de producción: SensorManager
# se crea con new y nunca se destruye (main.cpp).
add_executable(buho_exit_probe cpp/exit_probe.cpp ${BUHO_SENSORMANAGER_WITH_FAKES})
target_include_directories(buho_exit_probe PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/support ${CMAKE_CURRENT_SOURCE_DIR}/cpp/fakes)
target_link_libraries(buho_exit_probe PRIVATE buho_data_under_test Qt6::Network Qt6::SerialPort)

buho_add_qtest(tst_session_exit
    SOURCES cpp/tst_session_exit.cpp
    LIBS buho_data_under_test)
add_dependencies(tst_session_exit buho_exit_probe)
target_compile_definitions(tst_session_exit PRIVATE BUHO_EXIT_PROBE="$<TARGET_FILE:buho_exit_probe>")
