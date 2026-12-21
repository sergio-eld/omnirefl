include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

set(_extensions_dependencies)

if(NOT TARGET tl::expected)
    set(EXPECTED_BUILD_PACKAGE OFF CACHE BOOL "" FORCE)
    set(EXPECTED_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(tl_expected
        URL https://github.com/TartanLlama/expected/archive/refs/tags/v1.3.1.tar.gz
        URL_HASH SHA256=9a04f4f472fbb5c30bf60402f1ca626c4a76987f867978d0b8a35d7ab3fb8fe7)
    list(APPEND _extensions_dependencies tl_expected)
endif()

if(NOT TARGET tl::optional)
    set(OPTIONAL_BUILD_PACKAGE OFF CACHE BOOL "" FORCE)
    set(OPTIONAL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(tl_optional
        # Older Makefile generators do not notice changed patch commands.
        STAMP_DIR "${FETCHCONTENT_BASE_DIR}/tl_optional-constexpr-stamp"
        URL https://github.com/TartanLlama/optional/archive/refs/tags/v1.1.0.tar.gz
        URL_HASH SHA256=88ece79f3de5ccaec4191951a222f95cc80c4381dafd3163bdb1ff87cedf3118
        # Restore C++11 constexpr storage and emplace() under -fno-exceptions.
        PATCH_COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=<SOURCE_DIR>"
            -DPATCH_NAME=tl_optional-emplace.patch
            -P "${CMAKE_CURRENT_LIST_DIR}/serialization/patch_tl_optional.cmake"
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=<SOURCE_DIR>"
            -DPATCH_NAME=tl_optional-constexpr.patch
            -P "${CMAKE_CURRENT_LIST_DIR}/serialization/patch_tl_optional.cmake")
    list(APPEND _extensions_dependencies tl_optional)
endif()

if(NOT TARGET nonstd::string-view-lite)
    set(STRING_VIEW_LITE_OPT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(STRING_VIEW_LITE_OPT_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(string_view_lite
        URL https://github.com/nonstd-lite/string-view-lite/archive/refs/tags/v1.8.1.tar.gz
        URL_HASH SHA256=97b812275f07d02592efb092bd70366d310b2294f677644ea07828e6138b091d
        # Keep fallback char ordering consistent with unsigned-byte memcmp.
        PATCH_COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=<SOURCE_DIR>"
            -P "${CMAKE_CURRENT_LIST_DIR}/patch_string_view_lite.cmake")
    list(APPEND _extensions_dependencies string_view_lite)
endif()

if(NOT TARGET mpark_variant)
    set(MPARK_VARIANT_INCLUDE_TESTS "" CACHE STRING "" FORCE)
    FetchContent_Declare(mpark_variant
        URL https://github.com/mpark/variant/archive/refs/tags/v1.4.0.tar.gz
        URL_HASH SHA256=8f6b28ab3640b5d76d5b6664dda7257a4405ce59179220431b8fd196c79b2ecb)
    list(APPEND _extensions_dependencies mpark_variant)
endif()

if(_extensions_dependencies)
    # Keep dependency projects at the extensions' C++11 baseline.
    set(_extensions_parent_standard "${CMAKE_CXX_STANDARD}")
    set(CMAKE_CXX_STANDARD 11)
    set(_extensions_parent_folder "${CMAKE_FOLDER}")
    set(CMAKE_FOLDER "Dependencies")
    FetchContent_MakeAvailable(${_extensions_dependencies})
    set(CMAKE_FOLDER ${_extensions_parent_folder})
    foreach(_dependency IN LISTS _extensions_dependencies)
        set_property(DIRECTORY "${${_dependency}_SOURCE_DIR}"
            PROPERTY EXCLUDE_FROM_ALL TRUE)
    endforeach()
    if(_extensions_parent_standard)
        set(CMAKE_CXX_STANDARD "${_extensions_parent_standard}")
    else()
        unset(CMAKE_CXX_STANDARD)
    endif()
endif()

# Only binary examples need the C++11 span fallback. Upstream's top-level
# project unconditionally enables its tests, so fetch the headers alone.
function(omnirefl_use_span target)
    if(NOT TARGET tcb::span)
        FetchContent_Declare(tcb_span
            URL https://github.com/tcbrindle/span/archive/836dc6a0efd9849cb194e88e4aa2387436bb079b.tar.gz
            URL_HASH SHA256=66650479f85b92c6a6230706e4ac4a1bca18a7c7102fc7e02ad332f86548c9b6
            SOURCE_SUBDIR include)
        FetchContent_MakeAvailable(tcb_span)
        add_library(tcb::span INTERFACE IMPORTED)
        target_include_directories(tcb::span INTERFACE "${tcb_span_SOURCE_DIR}/include")
    endif()
    target_link_libraries(${target} INTERFACE tcb::span)
endfunction()
