cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

project(protobuf.guide LANGUAGES CXX)

get_filename_component(_protobuf_example "${CMAKE_CURRENT_LIST_DIR}" DIRECTORY)
if(NOT TARGET omni::protobuf)
    find_package(omnirefl_protobuf CONFIG REQUIRED
        PATHS "${_protobuf_example}" NO_DEFAULT_PATH)
endif()
include("${_protobuf_example}/cmake/google.cmake")

if(NOT TARGET gtest_main)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/release-1.12.1.tar.gz
        URL_HASH SHA256=81964fe578e9bd7c94dfdb09c8e4d6e6759e19967e397dbea48d1c10e45d0df2)
    FetchContent_MakeAvailable(googletest)
endif()

configure_file(guide.proto guide.proto @ONLY NEWLINE_STYLE LF)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/guide.pb.cc"
        "${CMAKE_CURRENT_BINARY_DIR}/guide.pb.h"
    COMMAND "${_protobuf_protoc}" --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
        -I "${CMAKE_CURRENT_BINARY_DIR}"
        "${CMAKE_CURRENT_BINARY_DIR}/guide.proto"
    DEPENDS ${_protobuf_protoc_dependencies} "${CMAKE_CURRENT_BINARY_DIR}/guide.proto"
    VERBATIM)
add_library(protobuf.guide.generated STATIC
    "${CMAKE_CURRENT_BINARY_DIR}/guide.pb.cc")
target_link_libraries(protobuf.guide.generated PUBLIC protobuf.example.google)
target_include_directories(protobuf.guide.generated PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")
set_target_properties(protobuf.guide.generated PROPERTIES
    CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)

add_executable(protobuf.guide main.cpp)
set_target_properties(protobuf.guide PROPERTIES
    OUTPUT_NAME protobuf_guide
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO)
target_link_libraries(protobuf.guide PRIVATE omni::protobuf gtest_main protobuf.guide.generated)
add_dependencies(protobuf.guide protobuf.guide.generated)
omni_reflected_target(protobuf.guide)

enable_testing()
if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    add_test(NAME protobuf.guide COMMAND protobuf.guide)
    set_tests_properties(protobuf.guide PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()
