if(BUILD_EXTENSIONS)
    add_library(protobuf INTERFACE)
    add_library(omni::protobuf ALIAS protobuf)
    target_compile_features(protobuf INTERFACE cxx_std_11)
    target_include_directories(protobuf INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
    target_link_libraries(protobuf INTERFACE extensions_common)
endif()

if(ENABLE_PACKAGE)
    install(DIRECTORY include/omnirefl/
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/omnirefl")
    install(FILES protobuf.cmake
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/omnirefl/components")
endif()
