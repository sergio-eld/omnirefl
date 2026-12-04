# Opt-in manual benchmark; ordinary example and CI builds leave it disabled.
if(NOT TARGET benchmark::benchmark)
    find_package(benchmark 1.9 CONFIG REQUIRED)
endif()
get_filename_component(_protobuf_example "${CMAKE_CURRENT_LIST_DIR}" DIRECTORY)
set(OMNI_PROTOBUF_BENCHMARK_SOURCE "${_protobuf_example}" CACHE PATH
    "Protobuf example source to measure, for comparing revisions")
if(NOT EXISTS
        "${OMNI_PROTOBUF_BENCHMARK_SOURCE}/include/omnirefl/protobuf.hpp")
    message(FATAL_ERROR "OMNI_PROTOBUF_BENCHMARK_SOURCE must point to a "
        "Protobuf example directory containing include/omnirefl/protobuf.hpp")
endif()
set(_models "${_protobuf_example}/tests")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/packet.pb.cc"
        "${CMAKE_CURRENT_BINARY_DIR}/packet.pb.h"
        "${CMAKE_CURRENT_BINARY_DIR}/custom_packet.pb.cc"
        "${CMAKE_CURRENT_BINARY_DIR}/custom_packet.pb.h"
    COMMAND "${_protobuf_protoc}"
        --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
        -I "${_models}" "${_models}/packet.proto" "${_models}/custom_packet.proto"
    DEPENDS ${_protobuf_protoc_dependencies} "${_models}/packet.proto" "${_models}/custom_packet.proto" VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/packed.pb.cc"
        "${CMAKE_CURRENT_BINARY_DIR}/packed.pb.h"
    COMMAND "${_protobuf_protoc}"
        --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
        -I "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/packed.proto"
    DEPENDS ${_protobuf_protoc_dependencies} "${CMAKE_CURRENT_SOURCE_DIR}/packed.proto" VERBATIM)
add_library(protobuf_benchmark_generated STATIC
    "${CMAKE_CURRENT_BINARY_DIR}/packet.pb.cc"
    "${CMAKE_CURRENT_BINARY_DIR}/custom_packet.pb.cc"
    "${CMAKE_CURRENT_BINARY_DIR}/packed.pb.cc")
target_include_directories(protobuf_benchmark_generated PUBLIC
    "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(protobuf_benchmark_generated PUBLIC protobuf.example.google)

add_executable(protobuf_compare main.cpp)
set_target_properties(protobuf_compare protobuf_benchmark_generated PROPERTIES
    CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_include_directories(protobuf_compare PRIVATE "${_models}")
# Keep fixtures and the Google oracle fixed when measuring another revision.
target_include_directories(protobuf_compare BEFORE PRIVATE
    "${OMNI_PROTOBUF_BENCHMARK_SOURCE}/include")
target_link_libraries(protobuf_compare PRIVATE
    omni::protobuf protobuf_benchmark_generated benchmark::benchmark)
# Reflection parses the generated header too, before compiling main.cpp.
add_dependencies(protobuf_compare protobuf_benchmark_generated)
omni_reflected_target(protobuf_compare)

add_custom_target(protobuf_benchmark
    COMMAND "$<TARGET_FILE:protobuf_compare>"
        --benchmark_min_time=0.3s
        --benchmark_repetitions=9
        --benchmark_enable_random_interleaving=true
        --benchmark_report_aggregates_only=true
        "--benchmark_out=${CMAKE_CURRENT_BINARY_DIR}/results.json"
        --benchmark_out_format=json
    DEPENDS protobuf_compare
    USES_TERMINAL VERBATIM)
