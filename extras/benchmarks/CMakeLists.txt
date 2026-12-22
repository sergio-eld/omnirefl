cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)
project(omnirefl_benchmarks LANGUAGES CXX)
enable_testing()
get_filename_component(omnirefl_PROJECTS_DIR
    "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(NOT TARGET omni::tool)
    find_package(omnirefl CONFIG REQUIRED COMPONENTS compat)
endif()
include("${omnirefl_PROJECTS_DIR}/cmake/toolchain_checks.cmake")
include("${omnirefl_PROJECTS_DIR}/cmake/test_dependencies.cmake")
omnirefl_supported_cpp_standards(_supported_cpp_standards)

option(RECORD_CONVERSION_ENABLE_PERF_COUNTERS
    "Enable Google Benchmark hardware counters through libpfm" OFF)
if(RECORD_CONVERSION_ENABLE_PERF_COUNTERS)
    set(BENCHMARK_ENABLE_LIBPFM ON CACHE BOOL "" FORCE)
endif()

# These settings apply to fetched Google Benchmark: omit its own tests and
# installation rules from Omnirefl's benchmark build and package.
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(google_benchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.9.5.tar.gz
    URL_HASH SHA256=9631341c82bac4a288bef951f8b26b41f69021794184ece969f8473977eaa340)
FetchContent_MakeAvailable(google_benchmark)

add_subdirectory(instrumentation)
if(_OMNI_CI_RUN)
    message(STATUS "omnirefl: skipping internal lookup benchmark in CI")
else()
    add_subdirectory(lookup_table)
endif()
omnirefl_check_cxx20_language(_benchmarks_has_cxx20)
if(_benchmarks_has_cxx20)
    add_subdirectory(record_conversion)
else()
    message(STATUS "omnirefl: skipping record_conversion: C++20 is not available")
endif()
if(NOT DEFINED BUILD_EXTENSIONS OR BUILD_EXTENSIONS)
    if(NOT TARGET omni::serialization)
        find_package(omnirefl CONFIG REQUIRED COMPONENTS serialization)
    endif()
    add_subdirectory("${omnirefl_PROJECTS_DIR}/extensions/serialization/benchmarks"
        extensions/serialization)
    if(NOT _OMNI_CI_RUN)
        add_subdirectory(record_shape_compile_cost)
    endif()
endif()
