cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

project(omnirefl_generated_inputs LANGUAGES CXX)

find_package(omnirefl CONFIG REQUIRED)

add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/model.hpp"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${CMAKE_CURRENT_SOURCE_DIR}/model.hpp.in"
        "${CMAKE_CURRENT_BINARY_DIR}/model.hpp"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/model.hpp.in"
    VERBATIM)
add_custom_target(generate_model DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/model.hpp")

add_executable(generated_inputs main.cpp)
set_target_properties(generated_inputs PROPERTIES
    CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_include_directories(generated_inputs PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
# Both compilation and reflection need the generated model declaration.
add_dependencies(generated_inputs generate_model)
omni_reflected_target(generated_inputs)
