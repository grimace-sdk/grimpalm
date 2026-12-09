include_guard(GLOBAL)

add_library(grimpalm_headers INTERFACE)
target_include_directories(grimpalm_headers SYSTEM INTERFACE "${GRIMPALM_TOOLCHAIN_ROOT}/include")
add_library(grimpalm::headers ALIAS grimpalm_headers)

file(GLOB GRIMPALM_RUNTIME_SOURCES
    "${GRIMPALM_TOOLCHAIN_ROOT}/runtime/*.c"
    "${GRIMPALM_TOOLCHAIN_ROOT}/runtime/${GRIMPALM_ARCH}/*.S"
    "${GRIMPALM_TOOLCHAIN_ROOT}/runtime/palm/*.c"
    "${GRIMPALM_TOOLCHAIN_ROOT}/runtime/libc/*.c"
)
list(FILTER GRIMPALM_RUNTIME_SOURCES EXCLUDE REGEX "/runtime/m68k/launcher")
file(GLOB GRIMPALM_COMPILER_RT_SOURCES
    "${GRIMPALM_TOOLCHAIN_ROOT}/runtime/compiler-rt/*.c"
    "${GRIMPALM_TOOLCHAIN_ROOT}/runtime/compiler-rt/${GRIMPALM_ARCH}/*.c"
    "${GRIMPALM_TOOLCHAIN_ROOT}/runtime/compiler-rt/${GRIMPALM_ARCH}/*.S"
)
foreach(replacement IN LISTS GRIMPALM_COMPILER_RT_SOURCES)
    if(replacement MATCHES "/compiler-rt/${GRIMPALM_ARCH}/([a-z0-9_]+)\\.(S|c)$")
        list(REMOVE_ITEM GRIMPALM_COMPILER_RT_SOURCES "${GRIMPALM_TOOLCHAIN_ROOT}/runtime/compiler-rt/${CMAKE_MATCH_1}.c")
    endif()
endforeach()
add_library(grimpalm_runtime STATIC EXCLUDE_FROM_ALL ${GRIMPALM_RUNTIME_SOURCES} ${GRIMPALM_COMPILER_RT_SOURCES})
target_include_directories(grimpalm_runtime PRIVATE "${GRIMPALM_TOOLCHAIN_ROOT}/include")
target_compile_options(grimpalm_runtime PRIVATE "$<$<COMPILE_LANGUAGE:C>:-fno-builtin>")
set_source_files_properties(${GRIMPALM_COMPILER_RT_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
if(GRIMPALM_ARCH STREQUAL "m68k")
    set_source_files_properties("${GRIMPALM_TOOLCHAIN_ROOT}/runtime/loader.c" PROPERTIES COMPILE_OPTIONS "-fpic;-mcmodel=small")
endif()
add_library(grimpalm::runtime ALIAS grimpalm_runtime)
