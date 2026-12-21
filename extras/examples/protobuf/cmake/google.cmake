# Private test/guide dependency. The example library has no Google dependency.
if(TARGET protobuf.example.google)
    get_target_property(_protobuf_protoc protobuf.example.google PROTOC)
    get_target_property(_protobuf_protoc_dependencies protobuf.example.google
        PROTOC_DEPENDENCIES)
    return()
endif()

include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# C++ packages sometimes prefix a language major: 4.22.0 means protoc 22.0.
function(_protobuf_release output version)
    if(version MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)(\\.0)?$")
        if(CMAKE_MATCH_1 GREATER_EQUAL 4 AND CMAKE_MATCH_1 LESS 22
                AND CMAKE_MATCH_2 GREATER_EQUAL 22)
            set(version "${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
        endif()
    endif()
    set(${output} "${version}" PARENT_SCOPE)
endfunction()

find_program(_protobuf_native_protoc protoc NO_CMAKE_FIND_ROOT_PATH)
if(_protobuf_native_protoc)
    execute_process(COMMAND "${_protobuf_native_protoc}" --version
        OUTPUT_VARIABLE _protobuf_protoc_version OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _protobuf_protoc_status)
    string(REPLACE "libprotoc " "" _protobuf_protoc_version "${_protobuf_protoc_version}")
endif()

# A host pkg-config library cannot be linked into a cross-compiled executable.
# Core interoperability needs the C++11-compatible runtime, even when this
# compiler can also build newer Google releases requiring a later standard.
if(NOT CMAKE_CROSSCOMPILING AND _protobuf_protoc_status EQUAL 0
        AND _protobuf_protoc_version VERSION_GREATER_EQUAL 3.15
        AND (NOT _protobuf_google_require_cxx11
            OR _protobuf_protoc_version VERSION_LESS 22))
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(_protobuf_google_pkg QUIET IMPORTED_TARGET protobuf)
        _protobuf_release(_protobuf_runtime_release "${_protobuf_google_pkg_VERSION}")
        if(TARGET PkgConfig::_protobuf_google_pkg
                AND _protobuf_runtime_release VERSION_EQUAL _protobuf_protoc_version)
            set(_protobuf_google_library PkgConfig::_protobuf_google_pkg)
        endif()
    endif()
    if(NOT _protobuf_google_library)
        # Version-file probing avoids importing an incompatible package before
        # falling back. CMake exposes rejected versions without loading targets.
        find_package(Protobuf "${_protobuf_protoc_version}" EXACT CONFIG QUIET)
        if(NOT Protobuf_FOUND)
            foreach(_version IN LISTS Protobuf_CONSIDERED_VERSIONS)
                _protobuf_release(_release "${_version}")
                if(_release VERSION_EQUAL _protobuf_protoc_version)
                    find_package(Protobuf "${_version}" EXACT CONFIG QUIET)
                    break()
                endif()
            endforeach()
        endif()
        if(TARGET protobuf::libprotobuf)
            set(_protobuf_google_library protobuf::libprotobuf)
        endif()
    endif()
endif()

if(_protobuf_google_library)
    set(_protobuf_protoc "${_protobuf_native_protoc}")
    message(STATUS "omnirefl: Google oracle uses installed protobuf ${_protobuf_protoc_version}")
else()
    message(STATUS "omnirefl: building pinned Google protobuf 3.21.12 for the oracle")
    # protoc runs on the host, independently of the target runtime's toolchain.
    set(_protobuf_protoc_platform "")
    if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
        if(CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
            set(_protobuf_protoc_platform linux-x86_64)
            set(_protobuf_protoc_hash
                3a4c1e5f2516c639d3079b1586e703fc7bcfa2136d58bda24d1d54f949c315e8)
        elseif(CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
            set(_protobuf_protoc_platform linux-aarch_64)
            set(_protobuf_protoc_hash
                2dd17f75d66a682640b136e31848da9fb2eefe68d55303baf8b32617374f6711)
        endif()
    elseif(CMAKE_HOST_APPLE)
        set(_protobuf_protoc_platform osx-universal_binary)
        set(_protobuf_protoc_hash
            1acab3d1f774d120d5a38bccb78fd379d35226b254dc258978bc45593478ca4c)
    elseif(CMAKE_HOST_WIN32)
        if(CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
            set(_protobuf_protoc_platform win64)
            set(_protobuf_protoc_hash
                71852a30cf62975358edfcbbff93086e8857a079c8e4d6904881aa968d65c7f9)
        elseif(CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86|i.86)$")
            set(_protobuf_protoc_platform win32)
            set(_protobuf_protoc_hash
                6de4ef4e65c7edb834a2a9fca6d85388adc5dd71fc8bff8b60569717d01dabea)
        endif()
    endif()
    set(_protobuf_downloaded_protoc "")
    if(_protobuf_protoc_platform)
        FetchContent_Declare(omnirefl_google_protoc
            URL "https://github.com/protocolbuffers/protobuf/releases/download/v21.12/protoc-21.12-${_protobuf_protoc_platform}.zip"
            URL_HASH "SHA256=${_protobuf_protoc_hash}")
        FetchContent_MakeAvailable(omnirefl_google_protoc)
        set(_protobuf_candidate "${omnirefl_google_protoc_SOURCE_DIR}/bin/protoc")
        if(CMAKE_HOST_WIN32)
            string(APPEND _protobuf_candidate ".exe")
        endif()
        # Published Linux binaries need glibc. Probe the actual executable so
        # incompatible hosts (including Alpine) keep the source-build fallback.
        execute_process(COMMAND "${_protobuf_candidate}" --version
            RESULT_VARIABLE _protobuf_candidate_status
            OUTPUT_VARIABLE _protobuf_candidate_version
            OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(_protobuf_candidate_status STREQUAL "0"
                AND _protobuf_candidate_version STREQUAL "libprotoc 3.21.12")
            set(_protobuf_downloaded_protoc "${_protobuf_candidate}")
            message(STATUS "omnirefl: Google oracle uses downloaded host protoc 3.21.12")
        else()
            message(STATUS "omnirefl: downloaded protoc cannot run on this host; building from source")
        endif()
    endif()
    # This release supports old C++11 toolchains without an Abseil dependency.
    # Keep dependency options and its C++ standard local to this function.
    function(_protobuf_fetch_google)
        set(CMAKE_CXX_STANDARD 11)
        if(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
            # Protobuf 3.21 applies C++ flags with add_definitions(). Its RC
            # rule excludes those flags for MSVC but omits clang-cl.
            set(CMAKE_RC_COMPILE_OBJECT
                "<CMAKE_RC_COMPILER> <DEFINES> <INCLUDES> /fo <OBJECT> <SOURCE>")
        endif()
        set(protobuf_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(protobuf_BUILD_CONFORMANCE OFF CACHE BOOL "" FORCE)
        set(protobuf_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(protobuf_INSTALL OFF CACHE BOOL "" FORCE)
        set(protobuf_WITH_ZLIB OFF CACHE BOOL "" FORCE)
        set(protobuf_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
        set(protobuf_MSVC_STATIC_RUNTIME OFF CACHE BOOL "" FORCE)
        if(CMAKE_CROSSCOMPILING OR _protobuf_downloaded_protoc)
            set(protobuf_BUILD_PROTOC_BINARIES OFF CACHE BOOL "" FORCE)
        else()
            set(protobuf_BUILD_PROTOC_BINARIES ON CACHE BOOL "" FORCE)
        endif()
        get_directory_property(_options COMPILE_OPTIONS)
        list(REMOVE_ITEM _options -Wall -Wextra -pedantic -Werror /W4 /WX)
        set_property(DIRECTORY PROPERTY COMPILE_OPTIONS "${_options}")
        FetchContent_Declare(omnirefl_google_protobuf
            URL https://github.com/protocolbuffers/protobuf/archive/refs/tags/v21.12.tar.gz
            URL_HASH SHA256=22fdaf641b31655d4b2297f9981fa5203b2866f8332d3c6333f6b0107bb320de)
        FetchContent_MakeAvailable(omnirefl_google_protobuf)
        # Match installed Protobuf headers. MSVC 19.43 otherwise promotes
        # C4267 in Google's has_bits.h to an error in generated consumers.
        target_include_directories(libprotobuf SYSTEM INTERFACE
            "${omnirefl_google_protobuf_SOURCE_DIR}/src")
        set_property(DIRECTORY "${omnirefl_google_protobuf_SOURCE_DIR}"
            PROPERTY EXCLUDE_FROM_ALL TRUE)
    endfunction()
    get_directory_property(_protobuf_options COMPILE_OPTIONS)
    _protobuf_fetch_google()
    set_property(DIRECTORY PROPERTY COMPILE_OPTIONS "${_protobuf_options}")
    set(_protobuf_google_library protobuf::libprotobuf)
    if(_protobuf_downloaded_protoc)
        set(_protobuf_protoc "${_protobuf_downloaded_protoc}")
    elseif(CMAKE_CROSSCOMPILING)
        # No runnable host binary is available; build the matching native tool.
        include(ExternalProject)
        FetchContent_GetProperties(omnirefl_google_protobuf
            SOURCE_DIR _protobuf_google_source)
        if(CMAKE_HOST_WIN32)
            find_program(_protobuf_host_cxx NAMES cl clang++ g++
                NO_CMAKE_FIND_ROOT_PATH)
            find_program(_protobuf_host_cc NAMES cl clang gcc
                NO_CMAKE_FIND_ROOT_PATH)
            set(_protobuf_host_suffix .exe)
        else()
            find_program(_protobuf_host_cxx NAMES c++ g++ clang++
                NO_CMAKE_FIND_ROOT_PATH)
            find_program(_protobuf_host_cc NAMES cc gcc clang
                NO_CMAKE_FIND_ROOT_PATH)
            set(_protobuf_host_suffix "")
        endif()
        if(NOT _protobuf_host_cxx OR NOT _protobuf_host_cc)
            message(FATAL_ERROR "The cross-build Google oracle needs native "
                "C and C++ compilers on PATH")
        endif()
        set(_protobuf_host_build "${CMAKE_CURRENT_BINARY_DIR}/google-host")
        set(_protobuf_protoc "${_protobuf_host_build}/protoc${_protobuf_host_suffix}")
        ExternalProject_Add(protobuf.example.host_protoc
            SOURCE_DIR "${_protobuf_google_source}"
            BINARY_DIR "${_protobuf_host_build}"
            CMAKE_ARGS
                "-DCMAKE_C_COMPILER:FILEPATH=${_protobuf_host_cc}"
                "-DCMAKE_CXX_COMPILER:FILEPATH=${_protobuf_host_cxx}"
                -DCMAKE_TOOLCHAIN_FILE:FILEPATH=
                -DCMAKE_C_FLAGS:STRING= -DCMAKE_CXX_FLAGS:STRING=
                -DCMAKE_BUILD_TYPE:STRING=Release -DCMAKE_CXX_STANDARD:STRING=11
                -Dprotobuf_BUILD_TESTS:BOOL=OFF -Dprotobuf_INSTALL:BOOL=OFF
                -Dprotobuf_BUILD_SHARED_LIBS:BOOL=OFF -Dprotobuf_WITH_ZLIB:BOOL=OFF
            BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --target protoc
                --config Release --parallel 1
            BUILD_BYPRODUCTS "${_protobuf_protoc}"
            INSTALL_COMMAND ""
            EXCLUDE_FROM_ALL TRUE)
        set(_protobuf_protoc_dependencies
            "${_protobuf_protoc}" protobuf.example.host_protoc)
    else()
        set(_protobuf_protoc protobuf::protoc)
    endif()
endif()

if(NOT _protobuf_protoc_dependencies)
    set(_protobuf_protoc_dependencies "${_protobuf_protoc}")
endif()

add_library(protobuf.example.google INTERFACE)
target_link_libraries(protobuf.example.google INTERFACE "${_protobuf_google_library}")
set_property(TARGET protobuf.example.google PROPERTY PROTOC "${_protobuf_protoc}")
set_property(TARGET protobuf.example.google PROPERTY
    PROTOC_DEPENDENCIES "${_protobuf_protoc_dependencies}")
