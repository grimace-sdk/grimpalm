include_guard(GLOBAL)

get_filename_component(GRIMPALM_TOOLCHAIN_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
enable_language(C)
enable_language(ASM)

include(GrimpalmRuntime)
include(GrimpalmTargets)
