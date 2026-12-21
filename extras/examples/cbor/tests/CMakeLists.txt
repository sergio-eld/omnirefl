if(NOT TARGET omni::cbor)
    find_package(omnirefl_cbor CONFIG REQUIRED
        PATHS "${CMAKE_CURRENT_LIST_DIR}/.." NO_DEFAULT_PATH)
endif()

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(_libcbor QUIET IMPORTED_TARGET libcbor)
endif()

if(TARGET PkgConfig::_libcbor AND NOT CMAKE_CROSSCOMPILING)
    add_library(cbor_libcbor_oracle STATIC libcbor_oracle.cpp)
    set_target_properties(cbor_libcbor_oracle PROPERTIES
        CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(cbor_libcbor_oracle PRIVATE PkgConfig::_libcbor)
else()
    message(WARNING "omnirefl: CBOR interoperability tests need a native build and the libcbor development package")
endif()

get_filename_component(_cbor_project_dir "${CMAKE_CURRENT_SOURCE_DIR}" DIRECTORY)
foreach(_standard IN LISTS _supported_cpp_standards)
    set(_target "cpp_${_standard}.cbor.test")
    add_executable(${_target} main.cpp policy.cpp)
    set_target_properties(${_target} PROPERTIES
        OUTPUT_NAME "cbor_test_cpp_${_standard}"
        CXX_STANDARD ${_standard} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_include_directories(${_target} PRIVATE "${_cbor_project_dir}/examples")
    target_link_libraries(${_target} PRIVATE gtest_main omni::cbor)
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
    if(TARGET cbor_libcbor_oracle)
        target_link_libraries(${_target} PRIVATE cbor_libcbor_oracle)
        target_compile_definitions(${_target} PRIVATE OMNI_CBOR_ORACLE)
    endif()
    omni_reflected_target(${_target})
    if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
        add_test(NAME ${_target} COMMAND ${_target})
    endif()
endforeach()
