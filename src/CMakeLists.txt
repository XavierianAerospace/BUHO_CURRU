# Bibliotecas de BUHO_CURRU (Etapa 2, ADR-0001: monolito modular hexagonal).
#
# Regla de dependencias:  app (Source_Files/, Header_Files/) -> core <- infrastructure
#   - buho_core:    dominio (telemetría, calidad, bus, sesión, configuración).
#                   Solo QtCore. No conoce red, puerto serie, video ni interfaz
#                   gráfica (la configuración sí lee y escribe sus archivos JSON).
#   - buho_storage: adaptador de persistencia (sesiones, formatos CSV, rutas).
# La prueba tests/check_core_dependencies.cmake comprueba la regla en CI.
#
# Los includes usan la ruta del módulo ("core/telemetry/SensorData.h"), de modo
# que cada dependencia es visible en el propio código.

add_library(buho_core STATIC
    core/telemetry/SensorData.h
    core/telemetry/TelemetryParser.h
    core/telemetry/TelemetryParser.cpp
    core/telemetry/LineFramer.h
    core/telemetry/LineFramer.cpp
    core/telemetry/TelemetryV1.h
    core/telemetry/TelemetryV1.cpp
    core/telemetry/CommandLink.h
    core/telemetry/CommandLink.cpp
    core/quality/QualityRules.h
    core/quality/QualityRules.cpp
    core/quality/DataCleaner.h
    core/quality/DataCleaner.cpp
    core/quality/SamplePipeline.h
    core/quality/SamplePipeline.cpp
    core/quality/RangeChecker.h
    core/bus/TelemetryBus.h
    core/bus/TelemetryBus.cpp
    core/session/SessionClock.h
    core/session/Timeline.h
    core/session/SessionClock.cpp
    core/config/AppConfig.h
    core/config/AppConfig.cpp
    core/view/SeriesBuffer.h
    core/view/SeriesBuffer.cpp
    core/view/TrajectoryBuffer.h
    core/view/TrajectoryBuffer.cpp
    core/view/LocalTangentPlane.h
    core/view/LocalTangentPlane.cpp
    core/view/RocketMesh.h
    core/view/RocketMesh.cpp
    core/flight/GeoMath.h
    core/flight/GeoMath.cpp
    core/flight/FlightTracker.h
    core/flight/FlightTracker.cpp
    core/flight/PhaseAlerts.h
    core/flight/LandingPredictor.h
    core/flight/LandingPredictor.cpp
    core/flight/QrCode.h
    core/flight/QrCode.cpp
)
target_include_directories(buho_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Valores por defecto de la configuración (ADR-0008): config/defaults.json se
# compila en buho_core como única fuente. Editarlo vuelve a configurar CMake.
set(BUHO_DEFAULTS_JSON_FILE "${PROJECT_SOURCE_DIR}/config/defaults.json")
file(READ "${BUHO_DEFAULTS_JSON_FILE}" BUHO_DEFAULTS_JSON)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${BUHO_DEFAULTS_JSON_FILE}")
configure_file(core/config/DefaultsJson.h.in
               "${CMAKE_CURRENT_BINARY_DIR}/generated/core/config/DefaultsJson.h" @ONLY)
target_include_directories(buho_core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(buho_core PUBLIC Qt6::Core)
target_compile_features(buho_core PUBLIC cxx_std_17)
buho_enable_warnings(buho_core)

add_library(buho_storage STATIC
    infrastructure/storage/DataPaths.h
    infrastructure/storage/DataPaths.cpp
    infrastructure/storage/SessionWriter.h
    infrastructure/storage/SessionWriter.cpp
    infrastructure/storage/TelemetryCsv.h
    infrastructure/storage/TelemetryCsv.cpp
    infrastructure/storage/SessionTools.h
    infrastructure/storage/SessionTools.cpp
    infrastructure/storage/ReplaySource.h
    infrastructure/storage/ReplaySource.cpp
    infrastructure/storage/FlightAnalysis.h
    infrastructure/storage/FlightAnalysis.cpp
)
target_link_libraries(buho_storage PUBLIC buho_core Qt6::Core)
buho_enable_warnings(buho_storage)

# Commit del árbol al configurar CMake (manifest.json: app.commit). El proyecto no
# declara un número de versión. Se vuelve a configurar en cada commit o cambio de
# rama (.git/logs/HEAD); los cambios sin commit no se reflejan.
set(BUHO_GIT_COMMIT "")
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short=12 HEAD
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        OUTPUT_VARIABLE BUHO_GIT_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(EXISTS "${PROJECT_SOURCE_DIR}/.git/logs/HEAD")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/.git/logs/HEAD")
    endif()
endif()
set_property(GLOBAL PROPERTY BUHO_GIT_COMMIT "${BUHO_GIT_COMMIT}")   # SBOM del paquete
set_source_files_properties(infrastructure/storage/SessionWriter.cpp PROPERTIES
    COMPILE_DEFINITIONS "BUHO_GIT_COMMIT=\"${BUHO_GIT_COMMIT}\"")

# Adaptadores de hardware y red, en bibliotecas propias para que las pruebas los
# sustituyan por dobles sin abrir puertos (COM3, TCP 5000).
add_library(buho_serial STATIC
    infrastructure/serial/SerialReader.h
    infrastructure/serial/SerialReader.cpp
)
target_include_directories(buho_serial PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(buho_serial PUBLIC buho_core Qt6::Core Qt6::SerialPort)
buho_enable_warnings(buho_serial)

add_library(buho_publish STATIC
    infrastructure/publish/DataTopic.h
    infrastructure/publish/DataTopic.cpp
    infrastructure/publish/MobileServer.h
    infrastructure/publish/MobileServer.cpp
)
target_link_libraries(buho_publish PUBLIC buho_core Qt6::Network)
buho_enable_warnings(buho_publish)

# Procesos externos supervisados (ADR-0007): visor y mapa offline.
# Registros con rotación (Etapa 7, TC-DIST-07): la aplicación y los procesos externos.
add_library(buho_logging STATIC
    infrastructure/logging/AppLog.h
    infrastructure/logging/AppLog.cpp
)
target_include_directories(buho_logging PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(buho_logging PUBLIC Qt6::Core)
buho_enable_warnings(buho_logging)

add_library(buho_process STATIC
    infrastructure/process/ProcessSupervisor.h
    infrastructure/process/ProcessSupervisor.cpp
)
target_include_directories(buho_process PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(buho_process PUBLIC buho_logging Qt6::Core)
buho_enable_warnings(buho_process)

# Herramienta de datos por línea de órdenes (Etapa 3): reproceso de raw.log,
# conversión de sesiones antiguas y exportación. Solo QtCore.
add_executable(buho_data tools/buho_data.cpp)
target_link_libraries(buho_data PRIVATE buho_storage)
buho_enable_warnings(buho_data)
