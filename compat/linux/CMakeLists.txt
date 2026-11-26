cmake_minimum_required(VERSION 3.16)
project(ZuCompleluxeLinuxCompat LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(ZUCOMPLELUXE_EDITION_LITE "Build Lite edition limits" OFF)

set(ZC_COMPAT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_library(zc_compat_core STATIC
    "${ZC_COMPAT_ROOT}/common/zc_vfs.c"
    "${ZC_COMPAT_ROOT}/common/zc_curv.c"
    "${ZC_COMPAT_ROOT}/common/zc_ico_extract.c"
    "${ZC_COMPAT_ROOT}/pe_runtime/zc_pe_loader.c"
    "${ZC_COMPAT_ROOT}/pe_runtime/zc_win32_shim.c"
    "${ZC_COMPAT_ROOT}/pe_runtime/zc_pe_runner.c"
)
target_include_directories(zc_compat_core PUBLIC
    "${ZC_COMPAT_ROOT}/common"
    "${ZC_COMPAT_ROOT}/pe_runtime"
)
target_compile_definitions(zc_compat_core PUBLIC
    ZUCOMPLELUXE_EDITION_LITE=$<BOOL:${ZUCOMPLELUXE_EDITION_LITE}>
)
target_link_libraries(zc_compat_core PUBLIC unicorn z m pthread)
