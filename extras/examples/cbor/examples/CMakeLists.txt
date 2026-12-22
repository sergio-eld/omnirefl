cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

project(cbor.example LANGUAGES CXX)

if(NOT TARGET omni::cbor)
    find_package(omnirefl_cbor CONFIG REQUIRED
        PATHS "${CMAKE_CURRENT_LIST_DIR}/.." NO_DEFAULT_PATH)
endif()

add_executable(cbor.example main.cpp)
set_target_properties(cbor.example PROPERTIES
    OUTPUT_NAME cbor_example
    CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_link_libraries(cbor.example PRIVATE omni::cbor)
omni_reflected_target(cbor.example)

if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    enable_testing()
    add_test(NAME cbor.example COMMAND cbor.example)
endif()
