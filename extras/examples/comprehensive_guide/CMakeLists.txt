# 3.18.2 is the current project floor for CMake APIs used by the package and
# reflected target integration.
cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

project(comprehensive_guide LANGUAGES CXX)

if(NOT TARGET omni::tool)
    find_package(omnirefl CONFIG REQUIRED COMPONENTS compat)
endif()

enable_testing()
if(NOT TARGET gtest_main)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    # The guide uses Google Test without Google Mock.
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(INSTALL_GMOCK OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/release-1.12.1.tar.gz
        URL_HASH SHA256=81964fe578e9bd7c94dfdb09c8e4d6e6759e19967e397dbea48d1c10e45d0df2)
    FetchContent_MakeAvailable(googletest)
    set_property(DIRECTORY "${googletest_SOURCE_DIR}" PROPERTY EXCLUDE_FROM_ALL TRUE)
endif()

# A build-time copy keeps the generated-header example self-contained.
# A real generator would replace this command and declare its output here.
set(_generated_model "${CMAKE_CURRENT_BINARY_DIR}/generated_model.hpp")
add_custom_command(
    OUTPUT "${_generated_model}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/generated_model.hpp.in"
        "${_generated_model}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generated_model.hpp.in"
    VERBATIM)
add_custom_target(generate_guide_model DEPENDS "${_generated_model}")

add_executable(comprehensive_guide main.cpp generated_headers.cpp)
set_property(TARGET comprehensive_guide PROPERTY CXX_STANDARD 20)
target_include_directories(comprehensive_guide PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

target_link_libraries(comprehensive_guide PRIVATE omni::compat gtest_main)

# Declare this before omni_reflected_target so reflection also waits for the
# generated header, including when comprehensive_guide.omni.force runs alone.
add_dependencies(comprehensive_guide generate_guide_model)
omni_reflected_target(comprehensive_guide)

add_test(NAME "comprehensive_guide.run_omni"
    COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}" -t comprehensive_guide.omni)

add_test(NAME "comprehensive_guide.build"
    COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}" -t comprehensive_guide --parallel)

set_tests_properties("comprehensive_guide.build" PROPERTIES
    DEPENDS "comprehensive_guide.run_omni")

if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    add_test(NAME "comprehensive_guide" COMMAND comprehensive_guide)
    set_tests_properties("comprehensive_guide" PROPERTIES
        DEPENDS "comprehensive_guide.build")
endif()
