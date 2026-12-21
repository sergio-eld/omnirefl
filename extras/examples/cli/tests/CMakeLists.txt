if(NOT TARGET omni::cli)
    find_package(omnirefl_cli CONFIG REQUIRED
        PATHS "${CMAKE_CURRENT_LIST_DIR}/.." NO_DEFAULT_PATH)
endif()

foreach(_standard IN LISTS _supported_cpp_standards)
    set(_target "cpp_${_standard}.cli.test")
    add_executable(${_target} main.cpp policy.cpp)
    set_target_properties(${_target} PROPERTIES
        OUTPUT_NAME "cli_test_cpp_${_standard}"
        CXX_STANDARD ${_standard} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(${_target} PRIVATE gtest_main omni::cli)
    # FIXME: [external] tl::optional 1.1.0 has unguarded throws in value().
    # Clang 6 rejects even unused bodies with -fno-exceptions. This test-only
    # exception follows the serialization checks; consumer flags stay untouched.
    # https://github.com/TartanLlama/optional/issues/56
    if("GNU" STREQUAL CMAKE_CXX_COMPILER_FRONTEND_VARIANT
        AND NOT ("Clang" STREQUAL CMAKE_CXX_COMPILER_ID
            AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 6
            AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 7))
        target_compile_options(${_target} PRIVATE -fno-exceptions)
    endif()
    omni_reflected_target(${_target})
    if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
        add_test(NAME ${_target} COMMAND ${_target})
    endif()
endforeach()
