# Experimental source package; point CMAKE_PREFIX_PATH at this example directory.
if(TARGET omni::protobuf)
    return()
endif()

if(NOT TARGET omni::refl)
    include(CMakeFindDependencyMacro)
    find_dependency(omnirefl CONFIG)
endif()

add_library(omni::protobuf INTERFACE IMPORTED)
set_target_properties(omni::protobuf PROPERTIES
    INTERFACE_COMPILE_FEATURES cxx_std_11
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/include")

if(TARGET extensions_common)
    target_link_libraries(omni::protobuf INTERFACE extensions_common)
else()
    include("${omnirefl_DIR}/components/dependencies.cmake")
    target_link_libraries(omni::protobuf INTERFACE
        omni::refl tl::expected tl::optional nonstd::string-view-lite
        mpark_variant)
endif()

omnirefl_use_span(omni::protobuf)
