# 3.18.2 is the current project floor for CMake APIs used by the package.
cmake_minimum_required(VERSION 3.18.2 FATAL_ERROR)

if(BUILD_EXTENSIONS OR ENABLE_TESTING OR ENABLE_BENCH)
    include(dependencies.cmake)
    add_library(extensions_common INTERFACE)
    # FIXME: [high] Rename the compat component and target to reflect that
    # they also expose shared mapping policies and validators.
    add_library(omni::compat ALIAS extensions_common)
    target_include_directories(extensions_common INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
    target_link_libraries(extensions_common INTERFACE
        omni::refl tl::expected tl::optional nonstd::string-view-lite
        mpark_variant tcb::span)
endif()

add_subdirectory(serialization)
add_subdirectory(cli)

if(ENABLE_PACKAGE)
    install(DIRECTORY include/omnirefl/
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/omnirefl")
    install(FILES compat.cmake dependencies.cmake patch_string_view_lite.cmake
        string_view_lite-compare.patch
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/omnirefl/components")
endif()

# TODO: Consider an OpenAPI/REST mapping component.
