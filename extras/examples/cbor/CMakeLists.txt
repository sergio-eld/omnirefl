cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

project(cbor_example LANGUAGES CXX)

find_package(omnirefl_cbor CONFIG REQUIRED
    PATHS "${CMAKE_CURRENT_SOURCE_DIR}" NO_DEFAULT_PATH)

enable_testing()

add_subdirectory(examples)

if("cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
    include(CheckCXXSourceCompiles)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    check_cxx_source_compiles([[
#if defined(_MSVC_LANG) ? _MSVC_LANG < 202002L : __cplusplus < 202002L
#  error "String template arguments require final C++20 mode"
#endif
#include <span>
#include <string_view>
static_assert(std::span<int>{}.empty());
template <typename T> struct binding { T selector; };
template <binding<int> Key> struct entry {};
entry<binding<int>{1}> e;
constexpr binding b{.selector = []<typename T>(T v) { return v; }};
static_assert(b.selector(std::string_view{"id"}) == "id");
int main() { return 0; }
]] _cbor_has_guide_features)
endif()

if(_cbor_has_guide_features)
    add_subdirectory(guide)
else()
    message(STATUS "omnirefl: cbor.guide requires C++20 aggregate deduction, class template arguments, span and templated lambdas")
endif()
