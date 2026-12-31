# The native library behind rebit/include/pocket_core.h: melonDS and the multi-console runtime,
# without anything for the web. Apps add this directory and link `pocket_core`.
cmake_minimum_required(VERSION 3.20)
project(pocket_core LANGUAGES C CXX)

if(EMSCRIPTEN)
    message(FATAL_ERROR "This repository is for native builds. The web cores are built from rebitplay/melonDS.")
endif()

option(POCKET_JIT "Include the JIT. Must be OFF for iOS, where an app may not generate code" ON)
set(POCKET_CORE_BUILD "core-dev" CACHE STRING "Release name of this core, core-N")
set(POCKET_CORE_REVISION "unknown" CACHE STRING "Commit the core is built from")
if(POCKET_JIT AND CMAKE_SYSTEM_NAME STREQUAL "iOS")
    message(FATAL_ERROR "Build iOS with -DPOCKET_JIT=OFF")
endif()

set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# No fused multiply-add of the compiler's choosing: every device of a room must calculate the same.
add_compile_options(-ffp-contract=off)

# The console runtime: several DS consoles, their radio, checkpoints.
set(REBIT_MELONDS_DUAL_NATIVE_JIT ${POCKET_JIT} CACHE BOOL "" FORCE)
set(REBIT_MELONDS_DUAL_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(REBIT_MELONDS_DUAL_COOPERATIVE OFF CACHE BOOL "" FORCE)
set(REBIT_MELONDS_ROLLBACK OFF CACHE BOOL "" FORCE)
get_filename_component(MELONDS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(MELONDS_SOURCE_DIR "${MELONDS_ROOT}" CACHE PATH "" FORCE)
add_subdirectory("${MELONDS_ROOT}/rebit/core" runtime)

add_library(pocket_core STATIC pocket_core.cpp ../session/link.cpp)
target_include_directories(pocket_core PUBLIC "${MELONDS_ROOT}/rebit/include" PRIVATE "${MELONDS_ROOT}/src")
target_link_libraries(pocket_core PRIVATE rebit_melonds_dual_runtime)
target_compile_definitions(pocket_core PRIVATE
    POCKET_CORE_BUILD="${POCKET_CORE_BUILD}"
    POCKET_CORE_REVISION="${POCKET_CORE_REVISION}"
    $<$<BOOL:${POCKET_JIT}>:REBIT_MELONDS_DUAL_NATIVE_JIT=1>)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_executable(pocket_core_smoke smoke.c)
    target_link_libraries(pocket_core_smoke PRIVATE pocket_core)
    set_target_properties(pocket_core_smoke PROPERTIES C_STANDARD 11 LINKER_LANGUAGE CXX)
    if(NOT CMAKE_CROSSCOMPILING)
        add_executable(core_test ../tests/core_test.cpp)
        target_link_libraries(core_test PRIVATE pocket_core)
        set_target_properties(core_test PROPERTIES CXX_STANDARD 20)
    endif()
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(scheduler_test ../core/src/scheduler_test.cpp)
    target_include_directories(scheduler_test PRIVATE
        $<TARGET_PROPERTY:rebit_melonds_dual_runtime,INCLUDE_DIRECTORIES>)
    target_compile_definitions(scheduler_test PRIVATE
        $<TARGET_PROPERTY:rebit_melonds_dual_runtime,COMPILE_DEFINITIONS>)
    target_link_libraries(scheduler_test PRIVATE rebit_melonds_dual_runtime core)
    set_target_properties(scheduler_test PROPERTIES CXX_STANDARD 20)
    add_executable(link_window_test ../tests/link_window_test.cpp)
    target_link_libraries(link_window_test PRIVATE pocket_core)
    set_target_properties(link_window_test PROPERTIES CXX_STANDARD 20)
    add_executable(room_test ../tests/room_test.cpp)
    target_link_libraries(room_test PRIVATE pocket_core)
    set_target_properties(room_test PROPERTIES CXX_STANDARD 20)
endif()
