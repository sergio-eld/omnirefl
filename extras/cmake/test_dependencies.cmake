include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# Enable FetchContent logging
set(FETCHCONTENT_QUIET OFF CACHE BOOL "" FORCE)

# The tests use Google Test without Google Mock.
set(BUILD_GMOCK OFF CACHE BOOL "Disable unused Google Mock targets" FORCE)
# do not let googletest install itself when run "cmake --install" / CPack
set(INSTALL_GTEST OFF CACHE BOOL "Disable installation of googletest" FORCE)
set(INSTALL_GMOCK OFF CACHE BOOL "Disable installation of googlemock" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_Declare(googletest
    # Last Google Test release supporting C++11.
    URL https://github.com/google/googletest/archive/refs/tags/release-1.12.1.tar.gz
    URL_HASH SHA256=81964fe578e9bd7c94dfdb09c8e4d6e6759e19967e397dbea48d1c10e45d0df2)

set(_dependencies_parent_folder "${CMAKE_FOLDER}")
set(CMAKE_FOLDER "Dependencies")
# Dependencies keep their own warning policy; project targets retain ours.
get_directory_property(_project_compile_options COMPILE_OPTIONS)
set(_dependency_compile_options ${_project_compile_options})
list(REMOVE_ITEM _dependency_compile_options -Wall -Wextra -pedantic -Werror /W4 /WX)
set_property(DIRECTORY PROPERTY COMPILE_OPTIONS "${_dependency_compile_options}")
FetchContent_MakeAvailable(googletest)
set_property(DIRECTORY PROPERTY COMPILE_OPTIONS "${_project_compile_options}")
# An empty parent must unset CMAKE_FOLDER, not create an empty IDE group.
set(CMAKE_FOLDER ${_dependencies_parent_folder})
set_property(DIRECTORY "${googletest_SOURCE_DIR}" PROPERTY EXCLUDE_FROM_ALL TRUE)
if(NOT TARGET GTest::GTest)
    add_library(GTest::GTest ALIAS gtest)
endif()

if(DEFINED omnirefl_DIR)
    # Keep strict project warnings out of third-party FetchContent targets.
    include("${omnirefl_DIR}/clean_build.cmake")
endif()
