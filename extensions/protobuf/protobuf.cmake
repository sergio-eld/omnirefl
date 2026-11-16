if(TARGET omni::protobuf)
    set(omnirefl_protobuf_FOUND TRUE)
    return()
endif()

foreach(_dependency IN ITEMS tl-expected tl-optional string-view-lite mpark_variant)
    find_package(${_dependency} CONFIG QUIET)
endforeach()

if(omnirefl_FIND_REQUIRED_protobuf)
    include("${CMAKE_CURRENT_LIST_DIR}/dependencies.cmake")
endif()

foreach(_dependency IN ITEMS
        tl::expected tl::optional nonstd::string-view-lite mpark_variant)
    if(NOT TARGET "${_dependency}")
        set(omnirefl_protobuf_FOUND FALSE)
        set(omnirefl_protobuf_NOT_FOUND_MESSAGE
            "omnirefl protobuf requires dependency target '${_dependency}'")
        return()
    endif()
endforeach()

add_library(omni::protobuf INTERFACE IMPORTED)
set_target_properties(omni::protobuf PROPERTIES
    INTERFACE_COMPILE_FEATURES cxx_std_11
    INTERFACE_INCLUDE_DIRECTORIES "${omnirefl_INCLUDE_DIR}"
    INTERFACE_LINK_LIBRARIES
        "omni::refl;tl::expected;tl::optional;nonstd::string-view-lite;mpark_variant")
set(omnirefl_protobuf_FOUND TRUE)
