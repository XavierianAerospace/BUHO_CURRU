# "0 singletons" (criterio de finalización de la Etapa 2, ARQ-02/ARQ-07).
#
# Falla si algún archivo de la aplicación declara un acceso global del tipo
#   static Clase* instance();      o un miembro   static ... m_instance
# Las piezas se crean en la raíz de composición (main.cpp) y se inyectan.
#
# Uso: cmake -DSOURCE_DIRS="<dir1>;<dir2>" -P check_no_singletons.cmake
if(NOT SOURCE_DIRS)
    message(FATAL_ERROR "Falta SOURCE_DIRS")
endif()

set(files "")
foreach(dir IN LISTS SOURCE_DIRS)
    file(GLOB_RECURSE found "${dir}/*.h" "${dir}/*.hpp" "${dir}/*.cpp")
    list(APPEND files ${found})
endforeach()
list(FILTER files EXCLUDE REGEX "/PyWindow/")

set(violations "")
foreach(file IN LISTS files)
    file(STRINGS "${file}" lines REGEX "static[ \t]+[A-Za-z_:<>]+[ \t]*\\*[ \t]*(instance[ \t]*\\(|m_instance)")
    foreach(line IN LISTS lines)
        list(APPEND violations "  ${file}: ${line}")
    endforeach()
endforeach()

if(violations)
    list(JOIN violations "\n" text)
    message(FATAL_ERROR "Quedan singletons:\n${text}")
endif()
list(LENGTH files count)
message(STATUS "Sin singletons en ${count} archivos")
