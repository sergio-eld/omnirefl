# Experimental source package; point CMAKE_PREFIX_PATH at this example directory.
if(TARGET omni::protobuf)
    return()
endif()

if(NOT TARGET omni::compat)
    include(CMakeFindDependencyMacro)
    find_dependency(omnirefl CONFIG COMPONENTS compat)
endif()

add_library(omni::protobuf INTERFACE IMPORTED)
target_include_directories(omni::protobuf INTERFACE "${CMAKE_CURRENT_LIST_DIR}/include")
target_link_libraries(omni::protobuf INTERFACE omni::compat)
