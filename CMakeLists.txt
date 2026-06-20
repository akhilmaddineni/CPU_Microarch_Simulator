cmake_minimum_required(VERSION 3.20)
project(cpu_microarch LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
    -Wsign-conversion
    -Wshadow
)

include_directories(include)

set(CPU_MICROARCH_SOURCES
    src/core/parser.cpp
    src/core/stats.cpp
    src/branch/branch_predictor.cpp
    src/memory/cache.cpp
    src/memory/memory_hierarchy.cpp
    src/ooo/ooo_cpu.cpp
)

add_library(cpu_microarch_lib ${CPU_MICROARCH_SOURCES})

add_executable(cpu_microarch
    src/main.cpp
)

target_link_libraries(cpu_microarch PRIVATE cpu_microarch_lib)

enable_testing()

add_executable(cpu_microarch_tests
    tests/test_main.cpp
)

target_link_libraries(cpu_microarch_tests PRIVATE cpu_microarch_lib)
target_compile_definitions(cpu_microarch_tests PRIVATE CPU_MICROARCH_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

add_test(NAME cpu_microarch_tests COMMAND cpu_microarch_tests)
