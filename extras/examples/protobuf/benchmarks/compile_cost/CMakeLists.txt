# Independent, opt-in compilation workload; never added to example or CI builds.
cmake_minimum_required(VERSION 3.18.2)
project(protobuf_compile_cost LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED YES)
set(CMAKE_CXX_EXTENSIONS NO)
set(OMNI_PROTOBUF_PERF_WIDTHS "20;40;80;160" CACHE STRING "Flat record widths")
set(OMNI_PROTOBUF_PERF_DEPTHS "4;8;16;32" CACHE STRING "Nested record depths")
if(NOT EXISTS "${OMNI_PERF_SOURCE_DIR}/extras/examples/protobuf/include/omnirefl/protobuf.hpp")
    message(FATAL_ERROR "Set OMNI_PERF_SOURCE_DIR to the repository revision to measure")
endif()
find_package(omnirefl CONFIG REQUIRED)
find_package(omnirefl_protobuf CONFIG REQUIRED
    PATHS "${OMNI_PERF_SOURCE_DIR}/extras/examples/protobuf" NO_DEFAULT_PATH)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/generate.py" "${CMAKE_CURRENT_BINARY_DIR}"
    --widths ${OMNI_PROTOBUF_PERF_WIDTHS} --depths ${OMNI_PROTOBUF_PERF_DEPTHS}
    RESULT_VARIABLE _generated)
if(NOT _generated EQUAL 0)
    message(FATAL_ERROR "Could not generate the Protobuf compile-cost workload")
endif()
foreach(_shape flat deep)
    if(_shape STREQUAL flat)
        set(_sizes ${OMNI_PROTOBUF_PERF_WIDTHS})
    else()
        set(_sizes ${OMNI_PROTOBUF_PERF_DEPTHS})
    endif()
    foreach(_size IN LISTS _sizes)
        foreach(_direction read write schema)
            set(_target "${_shape}_${_size}_${_direction}")
            add_library(${_target} STATIC
                "${CMAKE_CURRENT_BINARY_DIR}/${_target}.cpp")
            target_link_libraries(${_target} PRIVATE omni::protobuf)
            target_include_directories(${_target} BEFORE PRIVATE
                "${OMNI_PERF_SOURCE_DIR}/include"
                "${OMNI_PERF_SOURCE_DIR}/extensions/include")
            omni_reflected_target(${_target} LOG_LEVEL warning)
        endforeach()
    endforeach()
endforeach()
