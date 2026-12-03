cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)
project(protobuf_example LANGUAGES CXX)

find_package(omnirefl_protobuf CONFIG REQUIRED
    PATHS "${CMAKE_CURRENT_SOURCE_DIR}" NO_DEFAULT_PATH)

enable_testing()
add_subdirectory(guide)
