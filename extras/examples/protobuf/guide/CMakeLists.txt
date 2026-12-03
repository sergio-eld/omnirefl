cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

project(protobuf.guide LANGUAGES CXX)

if(NOT TARGET omni::protobuf)
    get_filename_component(_protobuf_example "${CMAKE_CURRENT_LIST_DIR}" DIRECTORY)
    find_package(omnirefl_protobuf CONFIG REQUIRED
        PATHS "${_protobuf_example}" NO_DEFAULT_PATH)
endif()

if(NOT TARGET gtest_main)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/release-1.12.1.tar.gz
        URL_HASH SHA256=81964fe578e9bd7c94dfdb09c8e4d6e6759e19967e397dbea48d1c10e45d0df2)
    FetchContent_MakeAvailable(googletest)
endif()

add_executable(protobuf.guide main.cpp)
set_target_properties(protobuf.guide PROPERTIES
    OUTPUT_NAME protobuf_guide
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO)
target_link_libraries(protobuf.guide PRIVATE omni::protobuf gtest_main)
omni_reflected_target(protobuf.guide)

enable_testing()
if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    add_test(NAME protobuf.guide COMMAND protobuf.guide)
endif()
