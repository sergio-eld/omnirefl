include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
include(CheckCXXSourceCompiles)

function(_serialization_check_cxx20_span result)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

    check_cxx_source_compiles(
        "#include <span>
        int main() {
            int value = 0;
            std::span<int> view{&value, 1};
            return view.empty();
        }"
        _serialization_has_cxx20_span)

    set(${result} "${_serialization_has_cxx20_span}" PARENT_SCOPE)
endfunction()

set(_serialization_dependencies)

if(NOT TARGET ryml::ryml)
    set(RYML_INSTALL OFF CACHE BOOL "" FORCE)
    # Parse errors use invocation-local jump recovery, without exceptions.
    set(RYML_DEFAULT_CALLBACK_USES_EXCEPTIONS OFF CACHE BOOL "" FORCE)
    set(RYML_CXX_STANDARD 11 CACHE STRING "" FORCE)

    set(_serialization_ryml_patch
        PATCH_COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=<SOURCE_DIR>"
            -P "${CMAKE_CURRENT_LIST_DIR}/patch_ryml_keys.cmake"
        # FIXME: [high] [external] Drop this patch once RapidYAML decodes
        # escaped UTF-16 pairs and rejects unpaired surrogates.
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=<SOURCE_DIR>"
            -DPATCH_NAME=ryml-surrogate-pairs.patch
            -P "${CMAKE_CURRENT_LIST_DIR}/apply_patch.cmake")
    # c4core assumes every C++20 standard library provides <span>.
    if("cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
        _serialization_check_cxx20_span(_serialization_has_cxx20_span)
        if(NOT _serialization_has_cxx20_span)
            list(APPEND _serialization_ryml_patch
                COMMAND "${CMAKE_COMMAND}"
                    "-DSOURCE_DIR=<SOURCE_DIR>/ext/c4core.src"
                    -P "${CMAKE_CURRENT_LIST_DIR}/patch_c4core_span.cmake")
        endif()
    endif()

    FetchContent_Declare(rapidyaml
        # Older Makefile generators do not notice changed patch commands.
        STAMP_DIR "${FETCHCONTENT_BASE_DIR}/rapidyaml-surrogate-pairs-stamp"
        # The source release includes vendored c4core and CMake helpers.
        URL https://github.com/biojppm/rapidyaml/releases/download/v0.16.0/rapidyaml.v0.16.0.src.tgz
        URL_HASH SHA256=a0ce80a8f4211580c8703e57acb813a28ca6ec80908f6eb926be94be8e98d39d
        ${_serialization_ryml_patch})
    list(APPEND _serialization_dependencies rapidyaml)
endif()

if(_serialization_dependencies)
    # Do not inherit the reflection tool's C++23 standard in dependencies.
    set(_serialization_parent_standard "${CMAKE_CXX_STANDARD}")
    set(CMAKE_CXX_STANDARD 11)
    set(_serialization_parent_folder "${CMAKE_FOLDER}")
    set(CMAKE_FOLDER "Dependencies")
    FetchContent_MakeAvailable(${_serialization_dependencies})
    # An empty parent must unset CMAKE_FOLDER, not create an empty IDE group.
    set(CMAKE_FOLDER ${_serialization_parent_folder})
    foreach(_dependency IN LISTS _serialization_dependencies)
        set_property(DIRECTORY "${${_dependency}_SOURCE_DIR}"
            PROPERTY EXCLUDE_FROM_ALL TRUE)
    endforeach()
    if("rapidyaml" IN_LIST _serialization_dependencies)
        # ryml overrides CMAKE_FOLDER with an empty folder of its own.
        set_property(TARGET ryml PROPERTY FOLDER "Dependencies")
        # A source override bypasses FetchContent's patch step.
        if(NOT FETCHCONTENT_SOURCE_DIR_RAPIDYAML)
            set_property(TARGET ryml PROPERTY OMNIREFL_PATCHED_RYML TRUE)
        endif()
    endif()
    if(_serialization_parent_standard)
        set(CMAKE_CXX_STANDARD "${_serialization_parent_standard}")
    else()
        unset(CMAKE_CXX_STANDARD)
    endif()
endif()
