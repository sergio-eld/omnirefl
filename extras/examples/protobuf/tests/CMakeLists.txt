if(NOT TARGET omni::protobuf)
    get_filename_component(_protobuf_example "${CMAKE_CURRENT_LIST_DIR}" DIRECTORY)
    find_package(omnirefl_protobuf CONFIG REQUIRED
        PATHS "${_protobuf_example}" NO_DEFAULT_PATH)
endif()
# Google is a test oracle, never a dependency of omni::protobuf.
find_program(_protoc protoc)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(_google_protobuf QUIET IMPORTED_TARGET protobuf)
endif()
if(_protoc AND TARGET PkgConfig::_google_protobuf
        AND NOT CMAKE_CROSSCOMPILING
        AND CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    add_executable(protobuf.test.schema schema.cpp)
    set_target_properties(protobuf.test.schema PROPERTIES
        CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(protobuf.test.schema PRIVATE omni::protobuf)
    omni_reflected_target(protobuf.test.schema)
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/model.proto"
        COMMAND protobuf.test.schema "${CMAKE_CURRENT_BINARY_DIR}/model.proto"
        DEPENDS protobuf.test.schema VERBATIM)
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/model.pb.cc"
            "${CMAKE_CURRENT_BINARY_DIR}/model.pb.h"
        COMMAND "${_protoc}" --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
            -I "${CMAKE_CURRENT_BINARY_DIR}"
            "${CMAKE_CURRENT_BINARY_DIR}/model.proto"
        DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/model.proto" VERBATIM)
    add_library(protobuf.test.google_oracle STATIC google_oracle.cpp
        "${CMAKE_CURRENT_BINARY_DIR}/model.pb.cc")
    # Current Google headers require C++17; the mapping itself remains C++11.
    set_target_properties(protobuf.test.google_oracle PROPERTIES
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_include_directories(protobuf.test.google_oracle PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(protobuf.test.google_oracle PRIVATE
        omni::protobuf PkgConfig::_google_protobuf)
else()
    message(WARNING "omnirefl: protobuf interoperability tests need a native build, protoc and the Google protobuf development package")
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
    if(TARGET protobuf.test.google_oracle)
        target_link_libraries(${_target} PRIVATE protobuf.test.google_oracle)
        target_compile_definitions(${_target} PRIVATE OMNI_PROTOBUF_ORACLE)
    endif()
    omni_reflected_target(${_target})
    if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
        add_test(NAME ${_target} COMMAND ${_target})
    endif()
endforeach()
