if(BUILD_EXTENSIONS)
    add_library(cli INTERFACE)
    add_library(omni::cli ALIAS cli)
    target_compile_features(cli INTERFACE cxx_std_11)
    target_include_directories(cli INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
    target_link_libraries(cli INTERFACE extensions_common)
endif()
if(ENABLE_PACKAGE)
    install(DIRECTORY include/omnirefl/
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/omnirefl")
    install(FILES cli.cmake
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/omnirefl/components")
endif()
