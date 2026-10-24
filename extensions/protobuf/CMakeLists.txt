if(BUILD_EXTENSIONS)
    include("${CMAKE_CURRENT_LIST_DIR}/../compat_dependencies.cmake")
    add_library(protobuf INTERFACE)
    add_library(omni::protobuf ALIAS protobuf)
    target_include_directories(protobuf INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include>)
    target_link_libraries(protobuf INTERFACE omni::refl tl::expected tl::optional)
endif()
if(ENABLE_PACKAGE)
    install(DIRECTORY include/omnirefl/
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/omnirefl")
    install(FILES protobuf.cmake
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/omnirefl/components")
    install(FILES ../compat_dependencies.cmake
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/omnirefl/components")
endif()
