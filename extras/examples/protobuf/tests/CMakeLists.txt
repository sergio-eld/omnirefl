if(NOT TARGET omni::protobuf)
    get_filename_component(_protobuf_example
        "${CMAKE_CURRENT_LIST_DIR}" DIRECTORY)
    find_package(omnirefl_protobuf CONFIG REQUIRED
        PATHS "${_protobuf_example}" NO_DEFAULT_PATH)
endif()
# The expected files feed both protoc and the C++ schema comparisons.
foreach(_model packet custom_packet defaulted_record)
    configure_file("${_model}.proto" "${_model}.proto" @ONLY NEWLINE_STYLE LF)
    file(READ "${CMAKE_CURRENT_BINARY_DIR}/${_model}.proto" "${_model}_schema")
endforeach()
configure_file(expected_schemas.hpp.in expected_schemas.hpp @ONLY NEWLINE_STYLE LF)

# Google is an independent oracle; the mapper itself remains dependency-free.
if("cxx_std_17" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
    include("${CMAKE_CURRENT_LIST_DIR}/../cmake/google.cmake")
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/packet.pb.cc"
            "${CMAKE_CURRENT_BINARY_DIR}/packet.pb.h"
            "${CMAKE_CURRENT_BINARY_DIR}/custom_packet.pb.cc"
            "${CMAKE_CURRENT_BINARY_DIR}/custom_packet.pb.h"
            "${CMAKE_CURRENT_BINARY_DIR}/defaulted_record.pb.cc"
            "${CMAKE_CURRENT_BINARY_DIR}/defaulted_record.pb.h"
        COMMAND "${_protobuf_protoc}" --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
            -I "${CMAKE_CURRENT_BINARY_DIR}"
            "${CMAKE_CURRENT_BINARY_DIR}/packet.proto"
            "${CMAKE_CURRENT_BINARY_DIR}/custom_packet.proto"
            "${CMAKE_CURRENT_BINARY_DIR}/defaulted_record.proto"
        DEPENDS ${_protobuf_protoc_dependencies}
            "${CMAKE_CURRENT_BINARY_DIR}/packet.proto"
            "${CMAKE_CURRENT_BINARY_DIR}/custom_packet.proto"
            "${CMAKE_CURRENT_BINARY_DIR}/defaulted_record.proto" VERBATIM)
    # Generated Google code needs C++17 and does not need reflection.
    add_library(protobuf.test.generated STATIC
        "${CMAKE_CURRENT_BINARY_DIR}/packet.pb.cc"
        "${CMAKE_CURRENT_BINARY_DIR}/custom_packet.pb.cc"
        "${CMAKE_CURRENT_BINARY_DIR}/defaulted_record.pb.cc")
    set_target_properties(protobuf.test.generated PROPERTIES
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_include_directories(protobuf.test.generated PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(protobuf.test.generated PUBLIC
        protobuf.example.google)
else()
    message(WARNING "omnirefl: protobuf interoperability tests require C++17")
endif()
foreach(_standard IN LISTS _supported_cpp_standards)
    set(_target "cpp_${_standard}.protobuf.test")
    add_executable(${_target} mapping.cpp policy.cpp)
    set_target_properties(${_target} PROPERTIES
        OUTPUT_NAME "protobuf_test_cpp_${_standard}"
        CXX_STANDARD ${_standard} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(${_target} PRIVATE gtest_main omni::protobuf)
    target_include_directories(${_target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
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
