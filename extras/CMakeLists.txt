cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)
project(omnirefl_projects LANGUAGES C CXX)

option(BUILD_EXAMPLES "Build the packaged examples" ON)
option(BUILD_TESTING "Build the packaged tests" ON)
option(BUILD_BENCHMARKS "Build the packaged benchmarks" ON)

if(BUILD_TESTING OR BUILD_EXAMPLES OR BUILD_BENCHMARKS)
    enable_testing()
    include("${CMAKE_CURRENT_LIST_DIR}/cmake/toolchain_checks.cmake")
endif()

if(BUILD_TESTING)
    add_subdirectory(tests "${CMAKE_BINARY_DIR}/tests")
endif()

if(BUILD_EXAMPLES)
    if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/examples/scratch/CMakeLists.txt")
        add_subdirectory(examples/scratch
            "${CMAKE_BINARY_DIR}/examples/scratch")
    endif()

    if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/examples/scratch_json/CMakeLists.txt")
        if(DEFINED BUILD_EXTENSIONS AND NOT BUILD_EXTENSIONS)
            message(STATUS
                "omnirefl: skipping scratch_json: extensions disabled")
        else()
            add_subdirectory(examples/scratch_json
                "${CMAKE_BINARY_DIR}/examples/scratch_json")
        endif()
    endif()

    if(NOT "cxx_std_23" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
        message(WARNING "omnirefl: sneak_peek disabled: C++23 is not available")
    else()
        omnirefl_check_cxx23_library(_examples_has_cxx23_library)
        if(_examples_has_cxx23_library)
            add_subdirectory(examples/sneak_peek
                "${CMAKE_BINARY_DIR}/examples/sneak_peek")
            if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
                add_test(NAME example.sneak_peek COMMAND sneak_peek)
            endif()
        else()
            message(WARNING "omnirefl: sneak_peek disabled: "
                "C++23 library requirements are not met "
                "(format, print, ranges::to, views::join_with)")
        endif()
    endif()

    if(NOT DEFINED BUILD_EXTENSIONS OR BUILD_EXTENSIONS)
        add_subdirectory(extensions/cli/examples
            "${CMAKE_BINARY_DIR}/extensions/cli/examples")
        if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
            add_test(NAME cli.example COMMAND cli.example --help)
        endif()
    else()
        message(STATUS "omnirefl: skipping cli.example: extensions disabled")
    endif()

    omnirefl_check_cxx20_language(_examples_has_guide_features)

    if(DEFINED BUILD_EXTENSIONS AND NOT BUILD_EXTENSIONS)
        message(STATUS
            "omnirefl: skipping cbor and protobuf examples: extensions disabled")
    else()
        add_subdirectory(examples/cbor "${CMAKE_BINARY_DIR}/examples/cbor")
        add_subdirectory(examples/protobuf
            "${CMAKE_BINARY_DIR}/examples/protobuf")
    endif()

    if(_examples_has_guide_features)
        omnirefl_check_cxx20_concepts(_examples_has_guide_concepts)
    endif()

    if(DEFINED BUILD_EXTENSIONS AND NOT BUILD_EXTENSIONS)
        message(STATUS
            "omnirefl: skipping json_ryml.guide: extensions disabled")
    elseif(NOT _examples_has_guide_features)
        message(STATUS "omnirefl: skipping json_ryml.guide: "
            "C++20 language features are not available")
    elseif(NOT _examples_has_guide_concepts)
        message(STATUS "omnirefl: skipping json_ryml.guide: "
            "C++20 <concepts> and iterator concepts are not available")
    else()
        add_subdirectory(extensions/serialization/guide
            "${CMAKE_BINARY_DIR}/extensions/serialization/guide")
    endif()

    if(DEFINED BUILD_EXTENSIONS AND NOT BUILD_EXTENSIONS)
        message(STATUS "omnirefl: skipping cli.guide: extensions disabled")
    elseif(NOT _examples_has_guide_features)
        message(STATUS "omnirefl: skipping cli.guide: C++20 language features are not available")
    else()
        add_subdirectory(extensions/cli/guide
            "${CMAKE_BINARY_DIR}/extensions/cli/guide")
    endif()

    if(_examples_has_guide_features)
        add_subdirectory(examples/comprehensive_guide
            "${CMAKE_BINARY_DIR}/examples/comprehensive_guide")
    else()
        message(STATUS "omnirefl: skipping comprehensive_guide: "
            "C++20 language features are not available")
    endif()
endif()

if(BUILD_BENCHMARKS)
    add_subdirectory(benchmarks "${CMAKE_BINARY_DIR}/benchmarks")
endif()
