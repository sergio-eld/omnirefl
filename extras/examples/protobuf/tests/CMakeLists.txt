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
set(_protobuf_google_require_cxx11 TRUE)
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/google.cmake")
unset(_protobuf_google_require_cxx11)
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
# The independent Google oracle covers every supported C++ standard.
add_library(protobuf.test.generated STATIC
    "${CMAKE_CURRENT_BINARY_DIR}/packet.pb.cc"
    "${CMAKE_CURRENT_BINARY_DIR}/custom_packet.pb.cc"
    "${CMAKE_CURRENT_BINARY_DIR}/defaulted_record.pb.cc")
set_target_properties(protobuf.test.generated PROPERTIES
    CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_include_directories(protobuf.test.generated PUBLIC
    "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(protobuf.test.generated PUBLIC
    protobuf.example.google)
foreach(_standard IN LISTS _supported_cpp_standards)
    set(_negative "cpp_${_standard}.negative.protobuf.invalid_field_name")
    add_executable(${_negative} EXCLUDE_FROM_ALL invalid_field_name.cpp)
    set_target_properties(${_negative} PROPERTIES
        CXX_STANDARD ${_standard} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(${_negative} PRIVATE omni::protobuf)
    omni_reflected_target(${_negative})
    add_test(NAME "${_negative}.build"
        COMMAND "${CMAKE_COMMAND}"
            "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
            "-DTARGET=${_negative}"
            "-DEXPECTED_MESSAGE=Protobuf field names must match"
            -P "${omnirefl_PROJECTS_DIR}/tests/tool/expect_compile_failure.cmake")
    set_tests_properties("${_negative}.build" PROPERTIES RUN_SERIAL TRUE)

    set(_mapping_target "cpp_${_standard}.protobuf.test")
    add_executable(${_mapping_target} mapping.cpp policy.cpp interoperability.cpp)
    set_target_properties(${_mapping_target} PROPERTIES
        OUTPUT_NAME "protobuf_test_cpp_${_standard}")
    # Inline round-trip models have their own executable; both targets share
    # the independent Google-generated code in every supported standard.
    set(_round_trip_target "cpp_${_standard}.protobuf.round_trip")
    add_executable(${_round_trip_target} round_trip.cpp)
    set_target_properties(${_round_trip_target} PROPERTIES
        OUTPUT_NAME "protobuf_round_trip_cpp_${_standard}")
    set(_test_targets ${_mapping_target} ${_round_trip_target})

    foreach(_target IN LISTS _test_targets)
        set_target_properties(${_target} PROPERTIES
            CXX_STANDARD ${_standard} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
        target_link_libraries(${_target} PRIVATE gtest_main omni::protobuf
            protobuf.test.generated)
        add_dependencies(${_target} protobuf.test.generated)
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
        omni_reflected_target(${_target})
        if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
            add_test(NAME ${_target} COMMAND ${_target})
        endif()
    endforeach()
endforeach()
