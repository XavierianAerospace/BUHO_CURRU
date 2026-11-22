# Bibliotecas de BUHO_CURRU (Etapa 2, ADR-0001: monolito modular hexagonal).
#
# Regla de dependencias:  app (Source_Files/, Header_Files/) -> core <- infrastructure
#   - buho_core:    dominio (telemetría, calidad). Solo QtCore. No conoce archivos,
#                   red, puerto serie, video ni interfaz gráfica.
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
    core/quality/DataCleaner.h
    core/quality/DataCleaner.cpp
    core/quality/RangeChecker.h
    core/bus/TelemetryBus.h
    core/bus/TelemetryBus.cpp
    core/session/SessionClock.h
    core/session/SessionClock.cpp
)
target_include_directories(buho_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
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
)
target_link_libraries(buho_storage PUBLIC buho_core Qt6::Core)
buho_enable_warnings(buho_storage)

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
)
target_link_libraries(buho_publish PUBLIC buho_core Qt6::Network)
buho_enable_warnings(buho_publish)
