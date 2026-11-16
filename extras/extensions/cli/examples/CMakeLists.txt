cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)
project(cli.example LANGUAGES CXX)
if(NOT TARGET omni::cli)
    find_package(omnirefl CONFIG REQUIRED COMPONENTS cli)
endif()
add_executable(cli.example main.cpp)
set_target_properties(cli.example PROPERTIES
    OUTPUT_NAME cli_example
    CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_link_libraries(cli.example PRIVATE omni::cli)
omni_reflected_target(cli.example)
