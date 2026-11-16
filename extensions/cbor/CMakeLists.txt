if(BUILD_EXTENSIONS)
    add_library(cbor INTERFACE)
    add_library(omni::cbor ALIAS cbor)
    target_include_directories(cbor INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
    target_compile_features(cbor INTERFACE cxx_std_11)
    target_link_libraries(cbor INTERFACE extensions_common)
endif()
if(ENABLE_PACKAGE)
    install(DIRECTORY include/omnirefl/
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/omnirefl")
    install(FILES cbor.cmake
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/omnirefl/components")
endif()
