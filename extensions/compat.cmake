if(TARGET omni::compat)
    set(omnirefl_compat_FOUND TRUE)
    return()
endif()

# Prefer dependencies supplied by the consumer. Optional components must
# leave the core package usable without downloading missing dependencies.
if(NOT TARGET tl::expected)
    find_package(tl-expected CONFIG QUIET)
endif()
if(NOT TARGET tl::optional)
    find_package(tl-optional CONFIG QUIET)
endif()
if(NOT TARGET nonstd::string-view-lite)
    find_package(string-view-lite CONFIG QUIET)
endif()

if(NOT TARGET mpark_variant)
    find_package(mpark_variant CONFIG QUIET)
endif()

if(omnirefl_FIND_REQUIRED_compat OR omnirefl_FIND_REQUIRED_serialization)
    include("${CMAKE_CURRENT_LIST_DIR}/dependencies.cmake")
endif()

set(_compat_dependencies
    tl::expected tl::optional nonstd::string-view-lite mpark_variant tcb::span)
foreach(_dependency IN LISTS _compat_dependencies)
    if(NOT TARGET "${_dependency}")
        set(omnirefl_compat_FOUND FALSE)
        set(omnirefl_compat_NOT_FOUND_MESSAGE
            "omnirefl compat requires dependency target '${_dependency}'")
        return()
    endif()
endforeach()

add_library(omni::compat INTERFACE IMPORTED)
target_compile_features(omni::compat INTERFACE cxx_std_11)
target_link_libraries(omni::compat INTERFACE omni::refl ${_compat_dependencies})
set(omnirefl_compat_FOUND TRUE)
