# Backend de video (Etapa 7; BLD-02, ADR-0011).
#
#   BUHO_VIDEO_BACKEND=AUTO  (por defecto) modo biblioteca si están las cuatro
#                            bibliotecas de FFmpeg (avcodec, avformat, swscale,
#                            avutil) con sus cabeceras; si no, modo CLI. Es lo
#                            que se hacía antes, pero exigiendo las cuatro (antes
#                            bastaba avcodec y se enlazaban las demás como
#                            «-NOTFOUND»).
#   BUHO_VIDEO_BACKEND=CLI   siempre ffmpeg.exe por línea de órdenes (el modo
#                            probado: Test_Results R-130).
#   BUHO_VIDEO_BACKEND=LIB   libav en proceso; la configuración falla y dice qué
#                            falta si no están las cuatro. Modo sin probar (COM-08).
#
# Resultado: BUHO_FFMPEG_TARGET (vacío en modo CLI) y BUHO_VIDEO_BACKEND_RESOLVED.
# HAS_FFMPEG se define solo en buho_app (antes con add_definitions, en todo).

set(BUHO_VIDEO_BACKEND "AUTO" CACHE STRING "Backend de video: AUTO, CLI o LIB")
set_property(CACHE BUHO_VIDEO_BACKEND PROPERTY STRINGS AUTO CLI LIB)
string(TOUPPER "${BUHO_VIDEO_BACKEND}" _buho_backend)
if(NOT _buho_backend MATCHES "^(AUTO|CLI|LIB)$")
    message(FATAL_ERROR "BUHO_VIDEO_BACKEND debe ser AUTO, CLI o LIB (es «${BUHO_VIDEO_BACKEND}»)")
endif()

set(BUHO_FFMPEG_TARGET "")
set(_buho_missing "")
if(NOT _buho_backend STREQUAL "CLI")
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(FFMPEG QUIET IMPORTED_TARGET libavcodec libavformat libswscale libavutil)
        if(FFMPEG_FOUND)
            set(BUHO_FFMPEG_TARGET PkgConfig::FFMPEG)
        endif()
    endif()
    if(NOT BUHO_FFMPEG_TARGET)
        set(_buho_ffmpeg_hints "C:/ffmpeg" "C:/ffmpeg/include" "C:/ffmpeg/lib"
            "/usr/local/include" "/usr/include" "/usr/include/x86_64-linux-gnu")
        find_path(BUHO_AVCODEC_INCLUDE_DIR libavcodec/avcodec.h PATHS ${_buho_ffmpeg_hints})
        set(_buho_libs "")
        foreach(lib avcodec avformat swscale avutil)
            string(TOUPPER "${lib}" _up)
            find_library(BUHO_${_up}_LIBRARY ${lib} PATHS ${_buho_ffmpeg_hints})
            if(BUHO_${_up}_LIBRARY)
                list(APPEND _buho_libs "${BUHO_${_up}_LIBRARY}")
            else()
                list(APPEND _buho_missing "biblioteca ${lib}")
            endif()
        endforeach()
        if(NOT BUHO_AVCODEC_INCLUDE_DIR)
            list(APPEND _buho_missing "cabecera libavcodec/avcodec.h")
        endif()
        if(NOT _buho_missing)
            add_library(FFMPEG::FFMPEG INTERFACE IMPORTED)
            set_target_properties(FFMPEG::FFMPEG PROPERTIES
                INTERFACE_INCLUDE_DIRECTORIES "${BUHO_AVCODEC_INCLUDE_DIR}"
                INTERFACE_LINK_LIBRARIES "${_buho_libs}")
            set(BUHO_FFMPEG_TARGET FFMPEG::FFMPEG)
        endif()
    endif()
endif()

if(BUHO_FFMPEG_TARGET)
    set(BUHO_VIDEO_BACKEND_RESOLVED "LIB")
elseif(_buho_backend STREQUAL "LIB")
    string(REPLACE ";" ", " _buho_missing_text "${_buho_missing}")
    message(FATAL_ERROR
        "BUHO_VIDEO_BACKEND=LIB, pero no se encontró FFmpeg para enlazar: falta ${_buho_missing_text}. "
        "Instale las bibliotecas de desarrollo de FFmpeg (compilación LGPL, ADR-0011) o use BUHO_VIDEO_BACKEND=CLI.")
else()
    set(BUHO_VIDEO_BACKEND_RESOLVED "CLI")
endif()
message(STATUS "Backend de video: ${BUHO_VIDEO_BACKEND_RESOLVED} (BUHO_VIDEO_BACKEND=${_buho_backend})")
