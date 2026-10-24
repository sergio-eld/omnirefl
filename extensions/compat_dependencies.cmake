include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
set(_omnirefl_compat_dependencies)
if(NOT TARGET tl::expected)
    set(EXPECTED_BUILD_PACKAGE OFF CACHE BOOL "" FORCE)
    set(EXPECTED_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(tl_expected
        URL https://github.com/TartanLlama/expected/archive/refs/tags/v1.3.1.tar.gz
        URL_HASH SHA256=9a04f4f472fbb5c30bf60402f1ca626c4a76987f867978d0b8a35d7ab3fb8fe7)
    list(APPEND _omnirefl_compat_dependencies tl_expected)
endif()
if(NOT TARGET tl::optional)
    set(OPTIONAL_BUILD_PACKAGE OFF CACHE BOOL "" FORCE)
    set(OPTIONAL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(tl_optional
        URL https://github.com/TartanLlama/optional/archive/refs/tags/v1.1.0.tar.gz
        URL_HASH SHA256=88ece79f3de5ccaec4191951a222f95cc80c4381dafd3163bdb1ff87cedf3118)
    list(APPEND _omnirefl_compat_dependencies tl_optional)
endif()
if(_omnirefl_compat_dependencies)
    FetchContent_MakeAvailable(${_omnirefl_compat_dependencies})
    foreach(_dependency IN LISTS _omnirefl_compat_dependencies)
        set_property(DIRECTORY "${${_dependency}_SOURCE_DIR}"
            PROPERTY EXCLUDE_FROM_ALL TRUE)
    endforeach()
endif()
