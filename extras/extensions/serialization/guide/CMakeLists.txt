cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

project(json_ryml.guide LANGUAGES CXX)

# The serialization extension supports C++11; preserve newer compiler defaults.
if(NOT DEFINED CMAKE_CXX_STANDARD
    AND CMAKE_CXX_STANDARD_COMPUTED_DEFAULT STREQUAL "98")
    set(CMAKE_CXX_STANDARD 11)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

include(CheckCXXSourceCompiles)

function(_json_ryml_check_cxx20_library result)
    set(_supported OFF)
    if("cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
        set(CMAKE_CXX_STANDARD 20)
        set(CMAKE_CXX_STANDARD_REQUIRED ON)
        set(CMAKE_CXX_EXTENSIONS OFF)
        check_cxx_source_compiles([[
#include <concepts>
#include <iterator>
constexpr bool accepts_integer(std::integral auto value) { return value == 42; }
static_assert(accepts_integer(42));
static_assert(std::input_iterator<const int *>);
int main() { return 0; }
]] _json_ryml_cxx20_library_probe)
        set(_supported "${_json_ryml_cxx20_library_probe}")
    endif()
    set(${result} "${_supported}" PARENT_SCOPE)
endfunction()

_json_ryml_check_cxx20_library(_json_ryml_has_cxx20_library)
if(NOT _json_ryml_has_cxx20_library)
    message(STATUS "omnirefl: skipping json_ryml.guide: "
        "C++20 <concepts> and iterator concepts are not available")
    return()
endif()

if(NOT TARGET omni::serialization)
    find_package(omnirefl CONFIG REQUIRED COMPONENTS serialization)
endif()

enable_testing()

if(NOT TARGET gtest_main)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(INSTALL_GMOCK OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
        # Last Google Test release supporting C++11.
        URL https://github.com/google/googletest/archive/refs/tags/release-1.12.1.tar.gz
        URL_HASH SHA256=81964fe578e9bd7c94dfdb09c8e4d6e6759e19967e397dbea48d1c10e45d0df2)
    FetchContent_MakeAvailable(googletest)
    set_property(DIRECTORY "${googletest_SOURCE_DIR}"
        PROPERTY EXCLUDE_FROM_ALL TRUE)
endif()

add_executable(json_ryml.guide main.cpp)
# The guide uses concepts and abbreviated templates; the extension stays C++11.
set_target_properties(json_ryml.guide PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO)
target_link_libraries(json_ryml.guide PRIVATE omni::serialization gtest_main)
omni_reflected_target(json_ryml.guide)

if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    add_test(NAME json_ryml.guide COMMAND json_ryml.guide)
endif()
