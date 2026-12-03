if(NOT TARGET omni::protobuf)
    get_filename_component(_protobuf_example
        "${CMAKE_CURRENT_LIST_DIR}" DIRECTORY)
    find_package(omnirefl_protobuf CONFIG REQUIRED
        PATHS "${_protobuf_example}" NO_DEFAULT_PATH)
endif()
# Google is a test oracle, never a dependency of omni::protobuf.
find_program(_protoc protoc)
if(_protoc)
    # Generated schemas use proto3 optional, enabled by default since 3.15.
    execute_process(COMMAND "${_protoc}" --version
        OUTPUT_VARIABLE _protoc_version OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _protoc_status)
    string(REGEX REPLACE "^libprotoc " "" _protoc_version "${_protoc_version}")
endif()
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(_google_protobuf QUIET IMPORTED_TARGET protobuf)
endif()
# Some C++ packages prefix the language major: 4.22.0 corresponds to protoc
# 22.0. protoc used 3.x numbering before release 22.
set(_protobuf_runtime_release "${_google_protobuf_VERSION}")
if(_protobuf_runtime_release MATCHES
        "^([0-9]+)\\.([0-9]+)\\.([0-9]+)(\\.0)?$")
    if(CMAKE_MATCH_1 GREATER_EQUAL 4 AND CMAKE_MATCH_1 LESS 22
            AND CMAKE_MATCH_2 GREATER_EQUAL 22)
        set(_protobuf_runtime_release "${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
    endif()
endif()
if(_protoc AND _protoc_status EQUAL 0
        AND _protoc_version VERSION_GREATER_EQUAL 3.15
        AND _protoc_version VERSION_EQUAL _protobuf_runtime_release
        AND TARGET PkgConfig::_google_protobuf
        AND "cxx_std_17" IN_LIST CMAKE_CXX_COMPILE_FEATURES
        AND NOT CMAKE_CROSSCOMPILING
        AND CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    add_executable(protobuf.test.schema schema.cpp)
    set_target_properties(protobuf.test.schema PROPERTIES
        CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(protobuf.test.schema PRIVATE omni::protobuf)
    omni_reflected_target(protobuf.test.schema)
    # Normalize the expected schema for Windows checkouts.
    configure_file(model.proto model.proto @ONLY NEWLINE_STYLE LF)
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/model.pb.cc"
            "${CMAKE_CURRENT_BINARY_DIR}/model.pb.h"
        BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/rendered.proto"
        COMMAND protobuf.test.schema
            "${CMAKE_CURRENT_BINARY_DIR}/rendered.proto"
        COMMAND "${CMAKE_COMMAND}" -E compare_files
            "${CMAKE_CURRENT_BINARY_DIR}/rendered.proto"
            "${CMAKE_CURRENT_BINARY_DIR}/model.proto"
        COMMAND "${_protoc}" --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
            -I "${CMAKE_CURRENT_BINARY_DIR}"
            "${CMAKE_CURRENT_BINARY_DIR}/model.proto"
        DEPENDS protobuf.test.schema
            "${CMAKE_CURRENT_BINARY_DIR}/model.proto" VERBATIM)
    # Generated Google code needs C++17 and does not need reflection.
    add_library(protobuf.test.generated STATIC
        "${CMAKE_CURRENT_BINARY_DIR}/model.pb.cc")
    set_target_properties(protobuf.test.generated PROPERTIES
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_include_directories(protobuf.test.generated PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(protobuf.test.generated PUBLIC
        PkgConfig::_google_protobuf)
else()
    message(WARNING "omnirefl: protobuf interoperability tests need a native "
        "C++17 build, protoc >= 3.15 and matching Google protobuf "
        "development libraries (protoc '${_protoc_version}', "
        "libprotobuf '${_google_protobuf_VERSION}')")
endif()
foreach(_standard IN LISTS _supported_cpp_standards)
    set(_target "cpp_${_standard}.protobuf.test")
    add_executable(${_target} mapping.cpp policy.cpp)
    set_target_properties(${_target} PROPERTIES
        OUTPUT_NAME "protobuf_test_cpp_${_standard}"
        CXX_STANDARD ${_standard} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(${_target} PRIVATE gtest_main omni::protobuf)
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
    # Use Google's generated API directly where its C++17 baseline is supported.
    # Ordinary mapping checks still cover C++11 and C++14.
    if(TARGET protobuf.test.generated AND _standard GREATER_EQUAL 17)
        target_sources(${_target} PRIVATE interoperability.cpp)
        target_link_libraries(${_target} PRIVATE protobuf.test.generated)
        add_dependencies(${_target} protobuf.test.generated)
    endif()
    omni_reflected_target(${_target})
    if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
        add_test(NAME ${_target} COMMAND ${_target})
    endif()
endforeach()
