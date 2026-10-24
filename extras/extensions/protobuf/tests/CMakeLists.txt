if(NOT TARGET omni::protobuf)
    find_package(omnirefl CONFIG REQUIRED COMPONENTS protobuf)
endif()
# Google is a test oracle, never a dependency of omni::protobuf.
find_program(_protoc protoc)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(_google_protobuf QUIET IMPORTED_TARGET protobuf)
endif()
if(_protoc AND TARGET PkgConfig::_google_protobuf
        AND CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
    add_executable(protobuf_schema schema.cpp)
    set_target_properties(protobuf_schema PROPERTIES
        CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(protobuf_schema PRIVATE omni::protobuf)
    omni_reflected_target(protobuf_schema)
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/model.proto"
        COMMAND protobuf_schema "${CMAKE_CURRENT_BINARY_DIR}/model.proto"
        DEPENDS protobuf_schema VERBATIM)
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/model.pb.cc"
            "${CMAKE_CURRENT_BINARY_DIR}/model.pb.h"
        COMMAND "${_protoc}" --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
            -I "${CMAKE_CURRENT_BINARY_DIR}"
            "${CMAKE_CURRENT_BINARY_DIR}/model.proto"
        DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/model.proto" VERBATIM)
    add_library(protobuf_google_oracle STATIC google_oracle.cpp
        "${CMAKE_CURRENT_BINARY_DIR}/model.pb.cc")
    # Current Google headers require C++17; the mapping itself remains C++11.
    set_target_properties(protobuf_google_oracle PROPERTIES
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_include_directories(protobuf_google_oracle PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(protobuf_google_oracle PRIVATE PkgConfig::_google_protobuf)
else()
    message(WARNING "omnirefl: protobuf interoperability tests need protoc and the Google protobuf development package")
endif()
foreach(_standard IN LISTS _supported_cpp_standards)
    set(_target "cpp_${_standard}.extensions.protobuf")
    add_executable(${_target} test.cpp)
    set_target_properties(${_target} PROPERTIES
        CXX_STANDARD ${_standard} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(${_target} PRIVATE gtest_main omni::protobuf)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
        target_compile_options(${_target} PRIVATE -fno-exceptions)
    endif()
    if(TARGET protobuf_google_oracle)
        target_link_libraries(${_target} PRIVATE protobuf_google_oracle)
        target_compile_definitions(${_target} PRIVATE OMNI_PROTOBUF_ORACLE)
    endif()
    omni_reflected_target(${_target})
    if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
        add_test(NAME ${_target} COMMAND ${_target})
    endif()
endforeach()
