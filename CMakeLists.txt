cmake_minimum_required(VERSION 3.20)

project(ZuCompleluxe
    VERSION 0.7.0
    DESCRIPTION "ZuCompleluxe - Reverse-Engineering & Standalone Patcher Framework for Zuma Deluxe"
    LANGUAGES C RC
)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if(NOT WIN32)
    message(FATAL_ERROR "ZuCompleluxe targets Win32 / MinGW x86 only.")
endif()

option(ZUCOMPLELUXE_BUILD_SIDECARS "Build 32-bit sidecar DLL modules into bin/modules/" ON)
set(ZUCOMPLELUXE_TARGET_W "1200" CACHE STRING "Default custom viewport width")
set(ZUCOMPLELUXE_TARGET_H "675" CACHE STRING "Default custom viewport height")
set(ZUCOMPLELUXE_VERSION_STR "v0.7" CACHE STRING "Embedded sidecar version string")

include(cmake/sources.cmake)

# Allow windres/RC out-of-source builds to resolve relative res/, bin/, and assets/ paths.
if(MINGW)
    string(APPEND CMAKE_RC_FLAGS " --include-dir=\"${CMAKE_CURRENT_SOURCE_DIR}\"")
endif()

set(ZC_CORE_SIDECAR_TARGETS "")

function(zc_add_sidecar_dll TARGET_NAME OUT_DIR)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEFS;LIBS" ${ARGN})
    add_library(${TARGET_NAME} SHARED ${ARG_SOURCES})
    set_target_properties(${TARGET_NAME} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${TARGET_NAME}"
        SUFFIX ".dll"
        RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${OUT_DIR}"
    )
    target_compile_definitions(${TARGET_NAME} PRIVATE ${ARG_DEFS})
    if(MINGW OR CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${TARGET_NAME} PRIVATE -m32 -O2 -s -Wall -Werror=int-conversion)
        target_link_options(${TARGET_NAME} PRIVATE
            -m32 -static -s
            -Wl,--kill-at
            -Wl,--no-insert-timestamp
            -Wl,--enable-stdcall-fixup
        )
    endif()
    if(ARG_LIBS)
        target_link_libraries(${TARGET_NAME} PRIVATE ${ARG_LIBS})
    endif()
endfunction()

if(ZUCOMPLELUXE_BUILD_SIDECARS)
    set(ZC_MODULES_OUT "${CMAKE_CURRENT_SOURCE_DIR}/bin/modules")

    zc_add_sidecar_dll(zumadllchecker "${ZC_MODULES_OUT}"
        SOURCES src/zumadllchecker.dll.c
        DEFS "ZUCOMPLELUXE_VERSION=\"${ZUCOMPLELUXE_VERSION_STR}\"" TARGET_W=${ZUCOMPLELUXE_TARGET_W} TARGET_H=${ZUCOMPLELUXE_TARGET_H}
        LIBS version uxtheme dwmapi gdi32 user32 advapi32 shell32 kernel32
    )
    zc_add_sidecar_dll(zumaextrapath "${ZC_MODULES_OUT}"
        SOURCES src/zumaextrapath.dll.c
    )
    zc_add_sidecar_dll(zumaextracolor "${ZC_MODULES_OUT}"
        SOURCES src/zumaextracolor.dll.c
    )
    zc_add_sidecar_dll(zumacustommap "${ZC_MODULES_OUT}"
        SOURCES src/zumacustommap.dll.c
    )
    zc_add_sidecar_dll(zumacplxcredit "${ZC_MODULES_OUT}"
        SOURCES src/zumacplxcredit.dll.c
    )
    zc_add_sidecar_dll(zumatestingkit "${ZC_MODULES_OUT}"
        SOURCES src/zumatestingkit.dll.c
    )
    zc_add_sidecar_dll(zumadisplay "${ZC_MODULES_OUT}"
        SOURCES src/zumadisplay.dll.c
        DEFS TARGET_W=${ZUCOMPLELUXE_TARGET_W} TARGET_H=${ZUCOMPLELUXE_TARGET_H}
        LIBS user32 gdi32
    )
    zc_add_sidecar_dll(zumareshandler "${ZC_MODULES_OUT}"
        SOURCES src/zumareshandler.dll.c
        DEFS TARGET_W=${ZUCOMPLELUXE_TARGET_W} TARGET_H=${ZUCOMPLELUXE_TARGET_H}
        LIBS user32 gdi32
    )
    zc_add_sidecar_dll(zumapriolayer "${ZC_MODULES_OUT}"
        SOURCES src/zumapriolayer.c src/zumapriolayer.def
        LIBS m
    )
    zc_add_sidecar_dll(zumapathattr "${ZC_MODULES_OUT}"
        SOURCES src/zumapathattr.dll.c src/zumapathattr.def
        LIBS m
    )

    list(APPEND ZC_CORE_SIDECAR_TARGETS
        zumadllchecker zumaextrapath zumaextracolor zumacustommap
        zumacplxcredit zumatestingkit zumadisplay zumareshandler
        zumapriolayer zumapathattr
    )

    set(_LOCAL_WEBP_INC "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/include")
    set(_LOCAL_WEBP_DEMUX "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/lib/libwebpdemux.a")
    set(_LOCAL_WEBP_DEC "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/lib/libwebpdecoder.a")
    if(EXISTS "${_LOCAL_WEBP_INC}/webp/demux.h" AND EXISTS "${_LOCAL_WEBP_DEMUX}" AND EXISTS "${_LOCAL_WEBP_DEC}")
        zc_add_sidecar_dll(zumawebpbg "${ZC_MODULES_OUT}"
            SOURCES src/zumawebpbg.dll.c src/zumawebp_player.c
            LIBS "${_LOCAL_WEBP_DEMUX}" "${_LOCAL_WEBP_DEC}"
        )
        target_include_directories(zumawebpbg PRIVATE "${_LOCAL_WEBP_INC}")
        zc_add_sidecar_dll(zumawebpsprite "${ZC_MODULES_OUT}"
            SOURCES src/zumawebpsprite.dll.c src/zumawebp_player.c
            LIBS "${_LOCAL_WEBP_DEMUX}" "${_LOCAL_WEBP_DEC}"
        )
        target_include_directories(zumawebpsprite PRIVATE "${_LOCAL_WEBP_INC}")
        list(APPEND ZC_CORE_SIDECAR_TARGETS zumawebpbg zumawebpsprite)
    else()
        find_library(WEBP_DEMUX_LIB NAMES webpdemux)
        find_library(WEBP_LIB NAMES webp)
        find_library(SHARPYUV_LIB NAMES sharpyuv)
        if(WEBP_DEMUX_LIB AND WEBP_LIB)
            set(_WEBP_SYS_LIBS "${WEBP_DEMUX_LIB}" "${WEBP_LIB}" m)
            if(SHARPYUV_LIB)
                list(APPEND _WEBP_SYS_LIBS "${SHARPYUV_LIB}")
            endif()
            zc_add_sidecar_dll(zumawebpbg "${ZC_MODULES_OUT}"
                SOURCES src/zumawebpbg.dll.c src/zumawebp_player.c
                LIBS ${_WEBP_SYS_LIBS}
            )
            zc_add_sidecar_dll(zumawebpsprite "${ZC_MODULES_OUT}"
                SOURCES src/zumawebpsprite.dll.c src/zumawebp_player.c
                LIBS ${_WEBP_SYS_LIBS}
            )
            list(APPEND ZC_CORE_SIDECAR_TARGETS zumawebpbg zumawebpsprite)
        else()
            message(STATUS "32-bit libwebp dev libraries not found; skipping optional zumawebpbg/zumawebpsprite targets.")
        endif()
    endif()
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/bin/Zuma_full.exe")
    add_executable(ZuCompleluxe WIN32
        ${ZC_APP_SOURCES}
        ${ZC_APP_HEADERS}
        res/zucompleluxe.rc
    )

    set_target_properties(ZuCompleluxe PROPERTIES
        OUTPUT_NAME "ZuCompleluxe"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    target_compile_definitions(ZuCompleluxe PRIVATE _WIN32_WINNT=0x0600)

    if(MINGW OR CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(ZuCompleluxe PRIVATE -O2 -s)
        target_link_options(ZuCompleluxe PRIVATE -s -mwindows)
    endif()

    target_link_libraries(ZuCompleluxe PRIVATE
        user32
        gdi32
        comctl32
        shell32
        ole32
        uuid
        dwmapi
        uxtheme
        wininet
        z
        gdiplus
        shlwapi
        crypt32
        advapi32
    )

    if(ZC_CORE_SIDECAR_TARGETS)
        add_dependencies(ZuCompleluxe ${ZC_CORE_SIDECAR_TARGETS})
    endif()
else()
    message(STATUS "bin/Zuma_full.exe not found (retail binary omitted from Git). Compiling app C sources as ZuCompleluxeAppObjs; run build_full.bat against your retail Zuma.exe to enable full standalone .exe resource linking.")
    add_library(ZuCompleluxeAppObjs OBJECT
        ${ZC_APP_SOURCES}
        ${ZC_APP_HEADERS}
    )
    target_compile_definitions(ZuCompleluxeAppObjs PRIVATE _WIN32_WINNT=0x0600)
    if(MINGW OR CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(ZuCompleluxeAppObjs PRIVATE -O2)
    endif()
    if(ZC_CORE_SIDECAR_TARGETS)
        add_dependencies(ZuCompleluxeAppObjs ${ZC_CORE_SIDECAR_TARGETS})
    endif()
endif()
