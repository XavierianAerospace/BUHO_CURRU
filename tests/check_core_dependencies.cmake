# Regla de dependencias del núcleo (ADR-0001; criterio de finalización de la Etapa 2):
#   src/core solo puede incluir la biblioteca estándar, QtCore y otros archivos de
#   src/core. Nada de interfaz gráfica, red, puerto serie, video, adaptadores
#   (src/infrastructure) ni aplicación.
#
# La compilación ya lo impide en parte (buho_core solo enlaza Qt6::Core, así que
# <QWidget> no se encuentra), pero los includes con prefijo de módulo
# (<QtWidgets/QWidget>) sí compilarían: esta comprobación los detecta.
#
# Uso: cmake -DCORE_DIR=<ruta a src/core> -P check_core_dependencies.cmake
cmake_minimum_required(VERSION 3.21)   # políticas actuales

if(NOT CORE_DIR OR NOT IS_DIRECTORY "${CORE_DIR}")
    message(FATAL_ERROR "CORE_DIR no válido: '${CORE_DIR}'")
endif()

file(GLOB_RECURSE sources "${CORE_DIR}/*.h" "${CORE_DIR}/*.hpp" "${CORE_DIR}/*.cpp")
list(LENGTH sources count)
if(count EQUAL 0)
    message(FATAL_ERROR "No hay archivos en ${CORE_DIR}")
endif()

set(violations "")
foreach(file IN LISTS sources)
    file(STRINGS "${file}" includes REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"]")
    foreach(line IN LISTS includes)
        string(REGEX REPLACE "^[ \t]*#[ \t]*include[ \t]*[<\"]([^>\"]+)[>\"].*$" "\\1" header "${line}")
        string(FIND "${line}" "\"" quote)
        set(bad FALSE)
        if(quote GREATER_EQUAL 0)
            # Includes del proyecto: solo otros archivos del núcleo.
            if(NOT header MATCHES "^core/")
                set(bad TRUE)
            endif()
        elseif(header MATCHES "^Qt[A-Za-z0-9]+/" AND NOT header MATCHES "^QtCore/")
            set(bad TRUE)
        elseif(header MATCHES "^(libavcodec|libavformat|libavutil|libswscale)/")
            set(bad TRUE)
        endif()
        if(bad)
            file(RELATIVE_PATH rel "${CORE_DIR}" "${file}")
            list(APPEND violations "  ${rel}: #include ${header}")
        endif()
    endforeach()
endforeach()

if(violations)
    list(JOIN violations "\n" text)
    message(FATAL_ERROR "src/core depende de módulos no permitidos:\n${text}")
endif()
message(STATUS "Regla de dependencias del núcleo: ${count} archivos, sin violaciones")
