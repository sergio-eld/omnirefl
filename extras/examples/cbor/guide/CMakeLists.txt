cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

project(cbor.guide LANGUAGES CXX)

# The CBOR mapper supports C++11; preserve newer compiler defaults.
if(NOT DEFINED CMAKE_CXX_STANDARD
    AND CMAKE_CXX_STANDARD_COMPUTED_DEFAULT STREQUAL "98")
    set(CMAKE_CXX_STANDARD 11)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

if(NOT TARGET omni::cbor)
    find_package(omnirefl_cbor CONFIG REQUIRED
        PATHS "${CMAKE_CURRENT_LIST_DIR}/.." NO_DEFAULT_PATH)
endif()

enable_testing()

include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# Independent CBOR encoder and decoder for the guide only.
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d)
FetchContent_MakeAvailable(nlohmann_json)

if(NOT TARGET gtest_main)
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

# nlohmann/json.hpp pulls in <valarray>. MinGW libstdc++ 10 declares
# begin(valarray<T>&) without noexcept in bits/range_access.h and defines
# it with noexcept in <valarray>. MinGW GCC 10 accepts both declarations,
# but Omnirefl's embedded Clang rejects them while parsing the guide.
# Keep the oracle in its own target so only the configured C++ compiler parses it.
# https://github.com/sergio-eld/omnirefl/actions/runs/50844130894/job/156926792043
add_library(cbor.guide.oracle STATIC oracle.cpp)
target_link_libraries(cbor.guide.oracle PRIVATE nlohmann_json::nlohmann_json)
set_target_properties(cbor.guide.oracle PROPERTIES
    CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)

add_executable(cbor.guide main.cpp)
# The guide uses designated initialization; the mapper stays C++11.
set_target_properties(cbor.guide PROPERTIES
    OUTPUT_NAME cbor_guide
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO)
target_link_libraries(cbor.guide PRIVATE omni::cbor gtest_main
    cbor.guide.oracle)
omni_reflected_target(cbor.guide)

if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    add_test(NAME cbor.guide COMMAND cbor.guide)
endif()
