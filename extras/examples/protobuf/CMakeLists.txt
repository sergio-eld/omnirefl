cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)
project(protobuf_example LANGUAGES CXX)

find_package(omnirefl_protobuf CONFIG REQUIRED
    PATHS "${CMAKE_CURRENT_SOURCE_DIR}" NO_DEFAULT_PATH)

enable_testing()

option(OMNI_PROTOBUF_BUILD_BENCHMARKS
    "Build the manual comparison with Google Protobuf" OFF)

# Keep capability checks in the enclosing project; the guide stays C++20.
if("cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
    include(CheckCXXSourceCompiles)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    # Match the guide's language features and range comparisons.
    check_cxx_source_compiles([[
#include <algorithm>
#include <filesystem>
#include <fstream>
#if !defined(__cpp_concepts) || __cpp_concepts < 201907L
#  error "C++20 concepts are required"
#endif
struct base {};
template <typename T = int> struct policy: base { T value; };
template <typename P = policy<>> struct mapping { P selected; };
constexpr mapping value{.selected = policy{.value = 42L}};
static_assert([]<typename T>(T v) { return v.selected.value == 42L; }(value));
constexpr int values[] = {1, 2};
static_assert(std::ranges::equal(values, values));
static_assert(std::ranges::is_permutation(values, values));
int main() {
  std::ifstream input{std::filesystem::path{}, std::ios::binary};
  return 0;
}
]] _protobuf_has_guide_features)
endif()
if(_protobuf_has_guide_features)
    include("${CMAKE_CURRENT_LIST_DIR}/cmake/google.cmake")
    add_subdirectory(guide)
    if(OMNI_PROTOBUF_BUILD_BENCHMARKS)
        add_subdirectory(benchmarks)
    endif()
else()
    if(OMNI_PROTOBUF_BUILD_BENCHMARKS)
        message(FATAL_ERROR "omnirefl: protobuf benchmarks require C++20 "
            "language features checked by this project")
    endif()
    message(WARNING "omnirefl: protobuf.guide disabled: "
        "C++20 concepts, templated lambdas, aggregate template argument "
        "deduction, range comparisons and filesystem paths are required")
endif()
