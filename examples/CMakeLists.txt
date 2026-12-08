cmake_minimum_required(VERSION 3.20)
project(grimpalm_examples C)
include(Grimpalm)

grimpalm_add_executable(hello hello/main.c NAME "Hello" CREATOR GPhl VERSION 0.1)

if(NOT GRIMPALM_ARCH STREQUAL "arm")
    return()
endif()

grimpalm_add_executable(fullscreen fullscreen/main.c NAME "Fullscreen" CREATOR GPfs VERSION 0.1)

grimpalm_add_executable(chunked fullscreen/main.c NAME "Chunked" CREATOR GPch VERSION 0.1 CHUNK_SIZE 4096)
target_compile_definitions(chunked PRIVATE FULLSCREEN_POINTER_TABLE)

grimpalm_add_executable(probe fullscreen/main.c NAME "Probe" CREATOR GPpr VERSION 0.1 STARTUP_ALERTS)
target_compile_definitions(probe PRIVATE FULLSCREEN_PROBE)

grimpalm_add_executable(smartonly fullscreen/main.c NAME "Smart Only" CREATOR GPso VERSION 0.1)
target_compile_definitions(smartonly PRIVATE FULLSCREEN_NO_INPUT_AREA_CALLS)

grimpalm_add_executable(memory memory/main.c NAME "Memory Probe" CREATOR GPmm VERSION 0.1)
