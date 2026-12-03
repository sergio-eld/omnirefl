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
    # Match concepts, templated lambdas and nested aggregate CTAD with bases.
    check_cxx_source_compiles([[
#if !defined(__cpp_concepts) || __cpp_concepts < 201907L
#  error "C++20 concepts are required"
#endif
struct base {};
template <typename T = int> struct policy: base { T value; };
template <typename P = policy<>> struct mapping { P selected; };
constexpr mapping value{.selected = policy{.value = 42L}};
static_assert([]<typename T>(T v) { return v.selected.value == 42L; }(value));
int main() { return 0; }
]] _protobuf_has_guide_features)
endif()
if(_protobuf_has_guide_features)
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
        "C++20 concepts, templated lambdas and aggregate template argument "
        "deduction are required")
endif()
