cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

project(cli_example LANGUAGES CXX)

find_package(omnirefl_cli CONFIG REQUIRED
    PATHS "${CMAKE_CURRENT_SOURCE_DIR}" NO_DEFAULT_PATH)

enable_testing()

add_executable(cli.example main.cpp)
set_target_properties(cli.example PROPERTIES
    OUTPUT_NAME cli_example
    CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_link_libraries(cli.example PRIVATE omni::cli)
omni_reflected_target(cli.example)

if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    add_test(NAME cli.example COMMAND cli.example --help)
endif()

if("cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
    include(CheckCXXSourceCompiles)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    check_cxx_source_compiles([[
#include <iterator>
#if defined(_MSVC_LANG) ? _MSVC_LANG < 202002L : __cplusplus < 202002L
#  error "String template arguments require final C++20 mode"
#endif
constexpr const char *argv[]{"tool"};
static_assert(std::size(argv) == 1);
struct base {};
template <typename T = int> struct policy : base { T value; };
constexpr policy p{.value = 42L};
template <policy<int>> struct key {};
key<policy<int>{.value = 1}> k;
int main() {}
]] _cli_has_guide_features)
endif()

if(_cli_has_guide_features)
    add_subdirectory(guide)
else()
    message(STATUS "omnirefl: skipping cli.guide: C++20 string template arguments, aggregate deduction, designated initialization and std::size are required")
endif()
