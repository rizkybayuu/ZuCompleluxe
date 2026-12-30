cmake_minimum_required(VERSION 3.20)

project(ZuCompleluxe
    VERSION 0.9.3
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
unset(ZUCOMPLELUXE_VERSION_STR CACHE)
set(ZUCOMPLELUXE_VERSION_STR "v${PROJECT_VERSION}")

include(cmake/sources.cmake)

# Allow windres/RC out-of-source builds to resolve relative res/, bin/, .build/, and assets/ paths.
if(MINGW)
    string(APPEND CMAKE_RC_FLAGS " --include-dir=\"${CMAKE_CURRENT_SOURCE_DIR}\" --include-dir=\"${CMAKE_CURRENT_SOURCE_DIR}/.build\"")
endif()

set(ZC_CORE_SIDECAR_TARGETS "")

function(zc_add_sidecar_dll TARGET_NAME OUT_DIR)
    cmake_parse_arguments(ARG "" "IMAGE_BASE" "SOURCES;DEFS;LIBS" ${ARGN})
    set(_ZC_RC_SOURCES "")
    if(NOT "${TARGET_NAME}" STREQUAL "zumaerrorreport" AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/res/sidecar_version.rc.in")
        set(ZC_MOD_NAME "${TARGET_NAME}")
        set(ZC_VER_MAJOR "${PROJECT_VERSION_MAJOR}")
        set(ZC_VER_MINOR "${PROJECT_VERSION_MINOR}")
        set(ZC_VER_PATCH "${PROJECT_VERSION_PATCH}")
        set(ZC_VER_TWEAK "${PROJECT_VERSION_TWEAK}")
        if("${ZC_VER_PATCH}" STREQUAL "")
            set(ZC_VER_PATCH "0")
        endif()
        if("${ZC_VER_TWEAK}" STREQUAL "")
            set(ZC_VER_TWEAK "0")
        endif()
        set(_ZC_VER_RC "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}_ver.rc")
        configure_file("${CMAKE_CURRENT_SOURCE_DIR}/res/sidecar_version.rc.in" "${_ZC_VER_RC}" @ONLY)
        list(APPEND _ZC_RC_SOURCES "${_ZC_VER_RC}")
    endif()
    add_library(${TARGET_NAME} SHARED ${ARG_SOURCES} ${_ZC_RC_SOURCES})
    set_target_properties(${TARGET_NAME} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${TARGET_NAME}"
        SUFFIX ".dll"
        RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${OUT_DIR}"
    )
    target_compile_definitions(${TARGET_NAME} PRIVATE ${ARG_DEFS} _WIN32_WINNT=0x0501 WINVER=0x0501)
    if(MINGW OR CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${TARGET_NAME} PRIVATE -m32 -O2 -march=i686 -mno-sse -mno-sse2 -mstackrealign -s -Wall -Werror=int-conversion)
        target_link_options(${TARGET_NAME} PRIVATE
            -m32 -static -s
            -Wl,--kill-at
            -Wl,--enable-stdcall-fixup
            -Wl,--major-os-version=5,--minor-os-version=1,--major-subsystem-version=5,--minor-subsystem-version=1
        )
        if(ARG_IMAGE_BASE)
            target_link_options(${TARGET_NAME} PRIVATE "-Wl,--image-base,${ARG_IMAGE_BASE}")
        endif()
    endif()
    if(ARG_LIBS)
        target_link_libraries(${TARGET_NAME} PRIVATE ${ARG_LIBS})
    endif()
endfunction()

if(ZUCOMPLELUXE_BUILD_SIDECARS)
    set(ZC_MODULES_OUT "${CMAKE_CURRENT_SOURCE_DIR}/bin/modules")

    zc_add_sidecar_dll(zumadllchecker "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x61400000
        SOURCES src/zumadllchecker.dll.c
        DEFS "ZUCOMPLELUXE_VERSION=\"${ZUCOMPLELUXE_VERSION_STR}\"" TARGET_W=${ZUCOMPLELUXE_TARGET_W} TARGET_H=${ZUCOMPLELUXE_TARGET_H}
        LIBS version gdi32 user32 advapi32 shell32 kernel32
    )
    zc_add_sidecar_dll(zumaextracurve "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x64000000
        SOURCES src/zumaextracurve.dll.c
    )
    zc_add_sidecar_dll(zumaextracolor "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x63c00000
        SOURCES src/zumaextracolor.dll.c
        LIBS m
    )
    zc_add_sidecar_dll(zumacustommap "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x65400000
        SOURCES src/zumacustommap.dll.c
    )
    zc_add_sidecar_dll(zumacplxcredit "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x62800000
        SOURCES src/zumacplxcredit.dll.c
    )
    zc_add_sidecar_dll(zumatestingkit "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x63000000
        SOURCES src/zumatestingkit.dll.c src/app/zc_proc_assets.c
        LIBS m
    )
    target_include_directories(zumatestingkit PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/src/app")
    zc_add_sidecar_dll(zumadisplay "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x61000000
        SOURCES src/zumadisplay.dll.c
        DEFS TARGET_W=${ZUCOMPLELUXE_TARGET_W} TARGET_H=${ZUCOMPLELUXE_TARGET_H}
        LIBS user32 gdi32
    )
    zc_add_sidecar_dll(zumareshandler "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x61c00000
        SOURCES src/zumareshandler.dll.c src/app/zc_proc_assets.c
        DEFS TARGET_W=${ZUCOMPLELUXE_TARGET_W} TARGET_H=${ZUCOMPLELUXE_TARGET_H}
        LIBS user32 gdi32 m
    )
    target_include_directories(zumareshandler PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/src/app")
    zc_add_sidecar_dll(zumapriority "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x66000000
        SOURCES src/zumapriority.c src/zumapriority.def
        LIBS m
    )
    target_include_directories(zumapriority PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumablends "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x65c00000
        SOURCES src/zumablends.c src/zumablends.def
        LIBS m
    )
    target_include_directories(zumablends PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumapathattr "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x64c00000
        SOURCES src/zumapathattr.dll.c src/zumapathattr.def
        LIBS m
    )
    target_include_directories(zumapathattr PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumaoverlay "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x62000000
        SOURCES src/zumaoverlay.c src/zumaoverlay.def
        LIBS m
    )
    target_include_directories(zumaoverlay PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumaextraoption "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x63400000
        SOURCES src/zumaextraoption.c src/zumaextraoption.def
        LIBS m
    )
    target_include_directories(zumaextraoption PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumacolorblind "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x62400000
        SOURCES src/zumacolorblind.c src/zumacolorblind.def
        LIBS m
    )
    target_include_directories(zumacolorblind PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumaerrorreport "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x65000000
        SOURCES src/zumaerrorreport.c src/zumaerrorreport.def res/zumaerrorreport.rc
        DEFS "ZUCOMPLELUXE_VERSION=\"${ZUCOMPLELUXE_VERSION_STR}\""
        LIBS user32 gdi32 shell32 advapi32 kernel32
    )
    target_include_directories(zumaerrorreport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumaextraskin "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x66800000
        SOURCES src/zumaextraskin.c src/zumaextraskin.def
    )
    target_include_directories(zumaextraskin PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumacustompath "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x62c00000
        SOURCES src/zumacustompath.c src/zumacustompath.def
    )
    target_include_directories(zumacustompath PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumacolorramp "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x61800000
        SOURCES src/zumacolorramp.c src/zumacolorramp.def
    )
    target_include_directories(zumacolorramp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumaachievement "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x64400000
        SOURCES src/zumaachievement.c src/app/zc_ach_assets.c src/zumaachievement.def
        DEFS ZC_ACH_USE_TINY_INFLATE
        LIBS gdi32 user32 kernel32 advapi32 m
    )
    target_include_directories(zumaachievement PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/src/app")
    zc_add_sidecar_dll(zumaextraadv "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x65800000
        SOURCES src/zumaextraadv.c src/zumaextraadv.def
    )
    target_include_directories(zumaextraadv PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    zc_add_sidecar_dll(zumapopup "${ZC_MODULES_OUT}"
        IMAGE_BASE 0x67400000
        SOURCES src/zumapopup.c src/zumapopup.def
        LIBS user32 kernel32
    )
    target_include_directories(zumapopup PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

    list(APPEND ZC_CORE_SIDECAR_TARGETS
        zumadllchecker zumaextracurve zumaextracolor zumacustommap
        zumacplxcredit zumatestingkit zumadisplay zumareshandler
        zumapriority zumablends zumapathattr zumaoverlay
        zumaextraoption zumacolorblind zumaerrorreport zumaextraskin zumacustompath zumacolorramp zumaachievement zumaextraadv zumapopup
    )

    set(_LOCAL_WEBP_INC "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/include")
    set(_LOCAL_WEBP_DEMUX "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/lib/libwebpdemux.a")
    set(_LOCAL_WEBP_DEC "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/lib/libwebpdecoder.a")
    if(EXISTS "${_LOCAL_WEBP_INC}/webp/demux.h" AND EXISTS "${_LOCAL_WEBP_DEMUX}" AND EXISTS "${_LOCAL_WEBP_DEC}")
        zc_add_sidecar_dll(zumawebploader "${ZC_MODULES_OUT}"
            IMAGE_BASE 0x66c00000
            SOURCES src/zumawebploader.c src/zumawebp_player.c src/zumawebploader.def
            LIBS "${_LOCAL_WEBP_DEMUX}" "${_LOCAL_WEBP_DEC}" m
        )
        target_include_directories(zumawebploader PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${_LOCAL_WEBP_INC}")
        zc_add_sidecar_dll(zumawebpplayer "${ZC_MODULES_OUT}"
            IMAGE_BASE 0x63800000
            SOURCES src/zumawebpplayer.c src/zumawebp_player.c src/zumawebpplayer.def
            LIBS "${_LOCAL_WEBP_DEMUX}" "${_LOCAL_WEBP_DEC}" m
        )
        target_include_directories(zumawebpplayer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${_LOCAL_WEBP_INC}")
        zc_add_sidecar_dll(zumatransition "${ZC_MODULES_OUT}"
            IMAGE_BASE 0x66400000
            SOURCES src/zumatransition.c src/zumawebp_player.c src/zumatransition.def
            LIBS "${_LOCAL_WEBP_DEC}" m
        )
        target_include_directories(zumatransition PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${_LOCAL_WEBP_INC}")
        list(APPEND ZC_CORE_SIDECAR_TARGETS zumawebploader zumawebpplayer zumatransition)
    else()
        find_library(WEBP_DEMUX_LIB NAMES webpdemux)
        find_library(WEBP_LIB NAMES webp)
        find_library(SHARPYUV_LIB NAMES sharpyuv)
        if(WEBP_DEMUX_LIB AND WEBP_LIB)
            set(_WEBP_SYS_LIBS "${WEBP_DEMUX_LIB}" "${WEBP_LIB}" m)
            if(SHARPYUV_LIB)
                list(APPEND _WEBP_SYS_LIBS "${SHARPYUV_LIB}")
            endif()
            zc_add_sidecar_dll(zumawebploader "${ZC_MODULES_OUT}"
                IMAGE_BASE 0x66c00000
                SOURCES src/zumawebploader.c src/zumawebp_player.c src/zumawebploader.def
                LIBS ${_WEBP_SYS_LIBS}
            )
            target_include_directories(zumawebploader PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
            zc_add_sidecar_dll(zumawebpplayer "${ZC_MODULES_OUT}"
                IMAGE_BASE 0x63800000
                SOURCES src/zumawebpplayer.c src/zumawebp_player.c src/zumawebpplayer.def
                LIBS ${_WEBP_SYS_LIBS}
            )
            target_include_directories(zumawebpplayer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
            zc_add_sidecar_dll(zumatransition "${ZC_MODULES_OUT}"
                IMAGE_BASE 0x66400000
                SOURCES src/zumatransition.c src/zumawebp_player.c src/zumatransition.def
                LIBS ${_WEBP_SYS_LIBS}
            )
            target_include_directories(zumatransition PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
            list(APPEND ZC_CORE_SIDECAR_TARGETS zumawebploader zumawebpplayer zumatransition)
        else()
            message(STATUS "32-bit libwebp dev libraries not found; skipping optional zumawebploader/zumawebpplayer targets.")
        endif()
    endif()
endif()

set(ZC_HOST_FULLGAME_GEN "" CACHE FILEPATH "Optional prebuilt host zc_fullgame_gen executable for cross-compilation")
set(ZC_HOST_ZDLL_PACK "" CACHE FILEPATH "Optional prebuilt host zc_zdll_pack executable for cross-compilation")

if(ZC_HOST_FULLGAME_GEN)
    set(_ZC_FULLGAME_GEN_CMD "${ZC_HOST_FULLGAME_GEN}")
    set(_ZC_FULLGAME_GEN_DEP "")
else()
    set(_FG_GEN_SOURCES builder/zc_fullgame_gen.c)
    set(_FG_GEN_DEFS "")
    set(_FG_GEN_INCS "")
    set(_FG_GEN_LIBS z)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/include/webp/demux.h" AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/lib/libwebpdemux.a" AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/lib/libwebpdecoder.a")
        list(APPEND _FG_GEN_SOURCES src/zumawebp_player.c)
        list(APPEND _FG_GEN_DEFS ZC_HAS_WEBP)
        list(APPEND _FG_GEN_INCS "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/include")
        set(_FG_GEN_LIBS "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/lib/libwebpdemux.a" "${CMAKE_CURRENT_SOURCE_DIR}/builder/libwebp/lib/libwebpdecoder.a" z)
    endif()
    add_executable(zc_fullgame_gen ${_FG_GEN_SOURCES})
    set_target_properties(zc_fullgame_gen PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    )
    if(_FG_GEN_DEFS)
        target_compile_definitions(zc_fullgame_gen PRIVATE ${_FG_GEN_DEFS})
    endif()
    if(_FG_GEN_INCS)
        target_include_directories(zc_fullgame_gen PRIVATE ${_FG_GEN_INCS})
    endif()
    if(MINGW OR CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(zc_fullgame_gen PRIVATE -O2 -s -Wall -Wextra -Werror)
        target_link_options(zc_fullgame_gen PRIVATE -s)
    endif()
    target_link_libraries(zc_fullgame_gen PRIVATE ${_FG_GEN_LIBS})
    set(_ZC_FULLGAME_GEN_CMD "$<TARGET_FILE:zc_fullgame_gen>")
    set(_ZC_FULLGAME_GEN_DEP zc_fullgame_gen)
endif()

set(ZC_FULLGAME_RC "${CMAKE_CURRENT_SOURCE_DIR}/.build/fullgame_full.rc")
set(ZC_FULLGAME_INC "${CMAKE_CURRENT_SOURCE_DIR}/.build/zc_fullgame_full.inc")
file(GLOB_RECURSE ZC_FULLGAME_ASSET_INPUTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/full-game/*")
add_custom_command(
    OUTPUT "${ZC_FULLGAME_RC}" "${ZC_FULLGAME_INC}"
    COMMAND ${_ZC_FULLGAME_GEN_CMD} full
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    DEPENDS ${_ZC_FULLGAME_GEN_DEP} ${ZC_FULLGAME_ASSET_INPUTS}
    COMMENT "Generating adaptive Full-Game manifest (.build/fullgame_full.rc, .build/zc_fullgame_full.inc)"
    VERBATIM
)
add_custom_target(ZcFullGameGen DEPENDS "${ZC_FULLGAME_RC}" "${ZC_FULLGAME_INC}")

if(ZC_HOST_ZDLL_PACK)
    set(_ZC_ZDLL_PACK_CMD "${ZC_HOST_ZDLL_PACK}")
    set(_ZC_ZDLL_PACK_DEP "")
else()
    add_executable(zc_zdll_pack builder/zc_zdll_pack.c)
    set_target_properties(zc_zdll_pack PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    )
    if(MINGW OR CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(zc_zdll_pack PRIVATE -O2 -s -Wall -Wextra -Werror)
        target_link_options(zc_zdll_pack PRIVATE -s)
    endif()
    target_link_libraries(zc_zdll_pack PRIVATE z)
    set(_ZC_ZDLL_PACK_CMD "$<TARGET_FILE:zc_zdll_pack>")
    set(_ZC_ZDLL_PACK_DEP zc_zdll_pack)
endif()

set(ZC_PACKED_MODULES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.build/staged_modules")
set(ZC_FULL_PACK_MODULES
    zumadllchecker zumawebploader zumawebpplayer zumaoverlay zumatransition zumaextracurve zumaextracolor
    zumacustommap zumacplxcredit zumatestingkit zumadisplay zumareshandler
    zumapriority zumablends zumapathattr zumaextraoption zumacolorblind zumaerrorreport zumaextraskin zumacustompath zumacolorramp zumaachievement zumaextraadv zumapopup
)
set(ZC_PACKED_ZDLL_OUTPUTS "")
foreach(_mod IN LISTS ZC_FULL_PACK_MODULES)
    set(_in_dll "${CMAKE_CURRENT_SOURCE_DIR}/bin/modules/${_mod}.dll")
    set(_out_zdll "${ZC_PACKED_MODULES_DIR}/${_mod}.dll")
    set(_cmd_deps ${_ZC_ZDLL_PACK_DEP})
    if(TARGET ${_mod})
        set(_in_dll "$<TARGET_FILE:${_mod}>")
        list(APPEND _cmd_deps ${_mod})
    else()
        list(APPEND _cmd_deps "${_in_dll}")
    endif()
    add_custom_command(
        OUTPUT "${_out_zdll}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${ZC_PACKED_MODULES_DIR}"
        COMMAND ${_ZC_ZDLL_PACK_CMD} stage "${_in_dll}" "${_out_zdll}"
        DEPENDS ${_cmd_deps}
        COMMENT "Staging ${_mod}.dll -> .build/staged_modules/${_mod}.dll"
        VERBATIM
    )
    list(APPEND ZC_PACKED_ZDLL_OUTPUTS "${_out_zdll}")
endforeach()

add_custom_target(ZcPackZdlls DEPENDS ${ZC_PACKED_ZDLL_OUTPUTS})

file(GLOB_RECURSE BEARSSL_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/bearssl/src/*.c")

add_executable(ZuCompleluxe WIN32
    ${ZC_APP_SOURCES}
    ${ZC_APP_HEADERS}
    ${BEARSSL_SOURCES}
    res/zucompleluxe.rc
)

set_source_files_properties(res/zucompleluxe.rc PROPERTIES
    OBJECT_DEPENDS "${ZC_FULLGAME_RC};${ZC_FULLGAME_INC}"
)

set_target_properties(ZuCompleluxe PROPERTIES
    LINK_DEPENDS "${ZC_PACKED_ZDLL_OUTPUTS}"
)

target_include_directories(ZuCompleluxe PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/.build"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/bearssl/inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/bearssl/src"
)

set_target_properties(ZuCompleluxe PROPERTIES
    OUTPUT_NAME "ZuCompleluxe"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_compile_definitions(ZuCompleluxe PRIVATE
    _WIN32_WINNT=0x0501
    WINVER=0x0501
    BR_SSE2=0
    BR_AES_X86NI=0
    BR_RDRAND=0
    BR_USE_WIN32_RAND=1
    BR_USE_WIN32_TIME=1
)

if(MINGW OR CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ZuCompleluxe PRIVATE -O2 -g0 -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables -fno-unwind-tables -march=i686 -mno-sse -mno-sse2 -mstackrealign)
    target_link_options(ZuCompleluxe PRIVATE
        -static -mwindows -s
        -Wl,--major-os-version=5,--minor-os-version=1,--major-subsystem-version=5,--minor-subsystem-version=1
        -Wl,--build-id,--nxcompat,--dynamicbase,--gc-sections,--tsaware
    )
endif()

target_link_libraries(ZuCompleluxe PRIVATE
    user32
    gdi32
    comctl32
    comdlg32
    shell32
    ole32
    oleaut32
    uuid
    z
    advapi32
)

add_dependencies(ZuCompleluxe ZcPackZdlls ZcFullGameGen ${ZC_CORE_SIDECAR_TARGETS})

add_custom_command(TARGET ZuCompleluxe POST_BUILD
    COMMAND ${_ZC_ZDLL_PACK_CMD} append-zip $<TARGET_FILE:ZuCompleluxe> "${CMAKE_CURRENT_SOURCE_DIR}/assets/full-game" "assets/full-game" "${CMAKE_CURRENT_SOURCE_DIR}/.build/staged_modules" "assets/modules"
    COMMAND ${_ZC_ZDLL_PACK_CMD} stamp $<TARGET_FILE:ZuCompleluxe>
    COMMENT "Appending full-game + module ZIP overlay and stamping PE header on $<TARGET_FILE_NAME:ZuCompleluxe>"
    VERBATIM
)
