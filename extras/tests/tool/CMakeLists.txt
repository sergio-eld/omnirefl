add_test(NAME omnirefl.cli.help COMMAND $<TARGET_FILE:omni::tool> --help)
set_tests_properties(omnirefl.cli.help PROPERTIES
    PASS_REGULAR_EXPRESSION
        "Usage: omnirefl -o <reflection.hpp> -c <source.cpp>")

add_test(NAME ccdb_query.cli.help
    COMMAND $<TARGET_FILE:omni::ccdb_query> --help)
set_tests_properties(ccdb_query.cli.help PROPERTIES
    PASS_REGULAR_EXPRESSION
        "Usage: ccdb_query <compile_commands.json> <source.cpp> \\[output-contains\\]")

add_test(NAME omnirefl.cli.version
    COMMAND $<TARGET_FILE:omni::tool> --version)
set_tests_properties(omnirefl.cli.version PROPERTIES
    PASS_REGULAR_EXPRESSION
        "omnirefl [0-9]+\\.[0-9]+\\.[0-9]+ \\(commit [^,)]+, LLVM [0-9]+\\.[0-9]+\\.[0-9]+\\)")

add_test(NAME ccdb_query.cli.version
    COMMAND $<TARGET_FILE:omni::ccdb_query> --version)
set_tests_properties(ccdb_query.cli.version PROPERTIES
    PASS_REGULAR_EXPRESSION
        "ccdb_query [0-9]+\\.[0-9]+\\.[0-9]+ \\(commit [^)]+\\)")

if(DEFINED omnirefl_DIR)
    function(_omnirefl_incremental_build_test name dependency)
        set(_configure_args ${ARGN})
        if(CMAKE_CROSSCOMPILING)
            list(APPEND _configure_args "-DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}")
        endif()
        add_test(NAME "omnirefl.integration.incremental_build.${name}"
            COMMAND ${CMAKE_COMMAND}
                -D "FIXTURE=${CMAKE_CURRENT_LIST_DIR}/integration/incremental_build"
                -D "ROOT=${CMAKE_CURRENT_BINARY_DIR}/integration/incremental_build/${name}"
                -D "DEPENDENCY=${dependency}"
                -D "GENERATOR=${CMAKE_GENERATOR}"
                -D "C_COMPILER=${CMAKE_C_COMPILER}"
                -D "CXX_COMPILER=${CMAKE_CXX_COMPILER}"
                -D "OMNIREFL_DIR=${omnirefl_DIR}"
                -D "CROSSCOMPILING=${CMAKE_CROSSCOMPILING}"
                -D "CONFIGURE_ARGS=${_configure_args}"
                -D "EXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
                -P "${CMAKE_CURRENT_LIST_DIR}/integration/run_incremental_build.cmake")
    endfunction()

    _omnirefl_incremental_build_test(direct_header model.hpp)
    _omnirefl_incremental_build_test(transitive_header fields.hpp)
    _omnirefl_incremental_build_test(pch.direct_header model.hpp -DUSE_PCH=ON)
    _omnirefl_incremental_build_test(pch.transitive_header fields.hpp -DUSE_PCH=ON)

    add_test(NAME omnirefl.integration.reconfigure
        COMMAND ${CMAKE_COMMAND}
            -D "FIXTURE=${CMAKE_CURRENT_LIST_DIR}/integration/reconfigure"
            -D "ROOT=${CMAKE_CURRENT_BINARY_DIR}/integration/reconfigure"
            -D "GENERATOR=${CMAKE_GENERATOR}"
            -D "C_COMPILER=${CMAKE_C_COMPILER}"
            -D "CXX_COMPILER=${CMAKE_CXX_COMPILER}"
            -D "OMNIREFL_DIR=${omnirefl_DIR}"
            -D "CROSSCOMPILING=${CMAKE_CROSSCOMPILING}"
            -D
                "CONFIGURE_ARGS=$<$<BOOL:${CMAKE_CROSSCOMPILING}>:-DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}>"
            -P "${CMAKE_CURRENT_LIST_DIR}/integration/run_reconfigure.cmake")

    add_test(NAME omnirefl.integration.dollar_path_source
        COMMAND ${CMAKE_COMMAND}
            -D "FIXTURE=${CMAKE_CURRENT_LIST_DIR}/integration/dollar_path"
            -D "ROOT=${CMAKE_CURRENT_BINARY_DIR}/integration"
            -D "GENERATOR=${CMAKE_GENERATOR}"
            -D "CXX_COMPILER=${CMAKE_CXX_COMPILER}"
            -D "OMNIREFL_DIR=${omnirefl_DIR}"
            -P "${CMAKE_CURRENT_LIST_DIR}/integration/run_dollar_path.cmake")

    add_test(NAME omnirefl.integration.source_shapes
        COMMAND ${CMAKE_COMMAND}
            -D "FIXTURE=${CMAKE_CURRENT_LIST_DIR}/integration/source_shapes"
            -D "ROOT=${CMAKE_CURRENT_BINARY_DIR}/integration/source_shapes"
            -D "GENERATOR=${CMAKE_GENERATOR}"
            -D "C_COMPILER=${CMAKE_C_COMPILER}"
            -D "CXX_COMPILER=${CMAKE_CXX_COMPILER}"
            -D "OMNIREFL_DIR=${omnirefl_DIR}"
            -D "CROSSCOMPILING=${CMAKE_CROSSCOMPILING}"
            -D "EXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
            -D "EXECUTABLES=generated_helpers;uppercase_cpp;language_cxx"
            -D "OMITTED_REFLECTION_STEMS=generated_absolute;generated_relative"
            -D "REQUIRED_REFLECTION_STEMS=generated_helpers;uppercase_cpp;language_cxx"
            -P
                "${CMAKE_CURRENT_LIST_DIR}/integration/run_project.cmake")

    add_test(NAME omnirefl.integration.empty_cpp_glob
        COMMAND ${CMAKE_COMMAND}
            -D "FIXTURE=${CMAKE_CURRENT_LIST_DIR}/integration/empty_cpp_glob"
            -D "ROOT=${CMAKE_CURRENT_BINARY_DIR}/integration/empty_cpp_glob"
            -D "GENERATOR=${CMAKE_GENERATOR}"
            -D "C_COMPILER=${CMAKE_C_COMPILER}"
            -D "CXX_COMPILER=${CMAKE_CXX_COMPILER}"
            -D "OMNIREFL_DIR=${omnirefl_DIR}"
            -P
                "${CMAKE_CURRENT_LIST_DIR}/integration/run_empty_cpp_glob.cmake")

    function(_omnirefl_accepted_cmake_project name)
        add_test(NAME "omnirefl.integration.${name}"
            COMMAND ${CMAKE_COMMAND}
                -D "FIXTURE=${CMAKE_CURRENT_LIST_DIR}/integration/${name}"
                -D "ROOT=${CMAKE_CURRENT_BINARY_DIR}/integration/${name}"
                -D "GENERATOR=${CMAKE_GENERATOR}"
                -D "C_COMPILER=${CMAKE_C_COMPILER}"
                -D "CXX_COMPILER=${CMAKE_CXX_COMPILER}"
                -D "OMNIREFL_DIR=${omnirefl_DIR}"
                -D "CROSSCOMPILING=${CMAKE_CROSSCOMPILING}"
                ${ARGN}
                -P
                    "${CMAKE_CURRENT_LIST_DIR}/integration/run_project.cmake")
    endfunction()

    _omnirefl_accepted_cmake_project(mixed_language_target
        -D "EXECUTABLES=mixed_language_target"
        -D "EXPECTED_DIAGNOSTICS=ignoring C translation units"
        -D "OMITTED_REFLECTION_STEMS=helper"
        -D "REQUIRED_REFLECTION_STEMS=main")
    _omnirefl_accepted_cmake_project(c_language_override
        -D "EXECUTABLES=c_language_override"
        -D "EXPECTED_DIAGNOSTICS=ignoring C translation units;skipped."
        -D "OMITTED_REFLECTION_STEMS=main")
    _omnirefl_accepted_cmake_project(relative_response_file
        -D "EXECUTABLES=relative_response_file"
        -D "REQUIRED_REFLECTION_STEMS=main")
    _omnirefl_accepted_cmake_project(functional_header
        -D "EXECUTABLES=functional_header")
    add_test(NAME omnirefl.integration.generated_inputs
        COMMAND ${CMAKE_COMMAND}
            -D "FIXTURE=${CMAKE_CURRENT_LIST_DIR}/integration/generated_inputs"
            -D "ROOT=${CMAKE_CURRENT_BINARY_DIR}/integration/generated_inputs"
            -D "GENERATOR=${CMAKE_GENERATOR}"
            -D "C_COMPILER=${CMAKE_C_COMPILER}"
            -D "CXX_COMPILER=${CMAKE_CXX_COMPILER}"
            -D "OMNIREFL_DIR=${omnirefl_DIR}"
            -D "CROSSCOMPILING=${CMAKE_CROSSCOMPILING}"
            -D "EXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
            -D
                "CONFIGURE_ARGS=$<$<BOOL:${CMAKE_CROSSCOMPILING}>:-DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}>"
            -P "${CMAKE_CURRENT_LIST_DIR}/integration/run_generated_inputs.cmake")
    set(_object_library_executables
        object_consumer injected_consumer static_consumer unreflected)
    if("17" IN_LIST _supported_cpp_standards)
        list(APPEND _object_library_executables standard_consumer)
    endif()
    _omnirefl_accepted_cmake_project(object_library
        -D "EXECUTABLES=${_object_library_executables}"
        -D "EXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
        -D
            "CONFIGURE_ARGS=$<$<BOOL:${CMAKE_CROSSCOMPILING}>:-DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}>")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux"
            AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
            AND CMAKE_SIZEOF_VOID_P EQUAL 8
            AND NOT CMAKE_CROSSCOMPILING)
        _omnirefl_accepted_cmake_project(host_libstdcxx
            -D "EXECUTABLES=host_libstdcxx"
            -D "REQUIRED_REFLECTION_STEMS=main")
    endif()
    if(NOT CMAKE_CROSSCOMPILING)
        # The two executables verify reflection against their own record shapes.
        _omnirefl_accepted_cmake_project(pch_shared_source
            -D "EXECUTABLES=one_field;two_fields"
            -D "EXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}")
    endif()

    function(_omnirefl_rejected_cmake_project name expected_diagnostics)
        add_test(NAME "omnirefl.integration.${name}"
            COMMAND ${CMAKE_COMMAND}
                -D "FIXTURE=${CMAKE_CURRENT_LIST_DIR}/integration/${name}"
                -D "ROOT=${CMAKE_CURRENT_BINARY_DIR}/integration/${name}"
                -D "GENERATOR=${CMAKE_GENERATOR}"
                -D "CXX_COMPILER=${CMAKE_CXX_COMPILER}"
                -D "OMNIREFL_DIR=${omnirefl_DIR}"
                -D "EXPECTED_DIAGNOSTICS=${expected_diagnostics}"
                -P
                    "${CMAKE_CURRENT_LIST_DIR}/integration/expect_configure_error.cmake")
    endfunction()

    _omnirefl_rejected_cmake_project(
        generator_expression_source
        "source generator;separate C++ target")
endif()

set(_omnirefl_cli_compile_source -c)
if(MSVC)
    set(_omnirefl_cli_compile_source /c)
endif()

add_test(NAME omnirefl.cli.conflicting_compile_source
    COMMAND $<TARGET_FILE:omni::tool>
        --resource-dir "${omnirefl_RESOURCE_DIR}"
        --log-level warning
        -o conflicting-source.omnirefl.hpp
        -c "${CMAKE_CURRENT_LIST_DIR}/cli_source.cpp"
        -- "${CMAKE_CXX_COMPILER}"
        "${_omnirefl_cli_compile_source}"
        "${CMAKE_CURRENT_LIST_DIR}/cli_other_source.cpp")
set_tests_properties(omnirefl.cli.conflicting_compile_source PROPERTIES
    PASS_REGULAR_EXPRESSION
        "warning: compiler source after `--` differs from omnirefl `-c`"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

add_test(NAME omnirefl.cli.conflicting_compile_source_silent
    COMMAND $<TARGET_FILE:omni::tool>
        --resource-dir "${omnirefl_RESOURCE_DIR}"
        --log-level silent
        -o conflicting-source-silent.omnirefl.hpp
        -c "${CMAKE_CURRENT_LIST_DIR}/cli_source.cpp"
        -- "${CMAKE_CXX_COMPILER}"
        "${_omnirefl_cli_compile_source}"
        "${CMAKE_CURRENT_LIST_DIR}/cli_other_source.cpp")
set_tests_properties(
    omnirefl.cli.conflicting_compile_source_silent PROPERTIES
    FAIL_REGULAR_EXPRESSION
        "warning: compiler source after `--` differs from omnirefl `-c`"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

add_test(NAME omnirefl.cli.conflicting_missing_compile_source
    COMMAND $<TARGET_FILE:omni::tool>
        --resource-dir "${omnirefl_RESOURCE_DIR}"
        --log-level warning
        -o conflicting-missing-source.omnirefl.hpp
        -c "${CMAKE_CURRENT_LIST_DIR}/cli_source.cpp"
        -- "${CMAKE_CXX_COMPILER}"
        "${_omnirefl_cli_compile_source}"
        missing-compile-source.cpp)
set_tests_properties(
    omnirefl.cli.conflicting_missing_compile_source PROPERTIES
    PASS_REGULAR_EXPRESSION
        "warning: compiler source after `--` differs from omnirefl `-c`"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

add_test(NAME omnirefl.cli.conflicting_relative_compile_source
    COMMAND $<TARGET_FILE:omni::tool>
        --resource-dir "${omnirefl_RESOURCE_DIR}"
        --log-level warning
        -o conflicting-relative-source.omnirefl.hpp
        -c "${CMAKE_CURRENT_LIST_DIR}/cli_source.cpp"
        -- "${CMAKE_CXX_COMPILER}"
        -working-directory "${CMAKE_CURRENT_LIST_DIR}"
        "${_omnirefl_cli_compile_source}"
        cli_other_source.cpp)
set_tests_properties(
    omnirefl.cli.conflicting_relative_compile_source PROPERTIES
    PASS_REGULAR_EXPRESSION
        "warning: compiler source after `--` differs from omnirefl `-c`"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

add_test(NAME omnirefl.cli.relative_output
    COMMAND $<TARGET_FILE:omni::tool>
        --resource-dir "${omnirefl_RESOURCE_DIR}"
        --log-level silent
        -o relative-output.omnirefl.hpp
        -c "${CMAKE_CURRENT_LIST_DIR}/cli_source.cpp"
        -- "${CMAKE_CXX_COMPILER}"
        "${_omnirefl_cli_compile_source}"
        "${CMAKE_CURRENT_LIST_DIR}/cli_source.cpp"
        -o ignored-object-file)
set_tests_properties(omnirefl.cli.relative_output PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

set(_omnirefl_cli_c_language -x c)
set(_omnirefl_cli_cxx_language -x c++)
if(MSVC)
    set(_omnirefl_cli_c_language /TC)
    set(_omnirefl_cli_cxx_language /TP)
endif()

function(_omnirefl_cli_language_test name source compiler expect_success)
    add_test(NAME "omnirefl.cli.${name}"
        COMMAND ${CMAKE_COMMAND}
            -D "TOOL=$<TARGET_FILE:omni::tool>"
            -D "RESOURCE_DIR=${omnirefl_RESOURCE_DIR}"
            -D "SOURCE=${CMAKE_CURRENT_LIST_DIR}/${source}"
            -D "COMPILER=${compiler}"
            -D "OUT=${CMAKE_CURRENT_BINARY_DIR}/${name}.omnirefl.hpp"
            -D "EXPECT_SUCCESS=${expect_success}"
            -D "LANGUAGE_ARGS=${ARGN}"
            -P "${CMAKE_CURRENT_LIST_DIR}/expect_cli_language.cmake")
endfunction()

_omnirefl_cli_language_test(
    implicit_c_language cli_language_source.c "${CMAKE_C_COMPILER}" FALSE)
_omnirefl_cli_language_test(
    explicit_c_language cli_source.cpp "${CMAKE_CXX_COMPILER}" FALSE
    ${_omnirefl_cli_c_language})
_omnirefl_cli_language_test(
    explicit_cxx_language cli_language_source.c "${CMAKE_C_COMPILER}" TRUE
    ${_omnirefl_cli_cxx_language})

# `/Fonts/include` intentionally follows the include option. A broad `/Fo*`
# filter drops that value, leaving the include option to consume the first
# response-file definition that compiler_response_file.cpp requires.
if("MSVC" STREQUAL CMAKE_CXX_COMPILER_ID)
    set(_msvc_response_file TRUE)
    set(_compiler_response_file
        "${CMAKE_CURRENT_BINARY_DIR}/compiler-response-file-msvc.rsp")
    file(WRITE "${_compiler_response_file}"
        "/DOMNI_RESPONSE_FILE_EXPANDED\n"
        [=["/DOMNI_RESPONSE_TEXT=\"left right\""]=] "\n")

    add_test(NAME omnirefl.integration.compiler_response_file_msvc
        COMMAND $<TARGET_FILE:omni::tool>
            --resource-dir "${omnirefl_RESOURCE_DIR}"
            --log-level silent
            -o compiler-response-file-msvc.omnirefl.hpp
            -c "${CMAKE_CURRENT_LIST_DIR}/compiler_response_file.cpp"
            -- "${CMAKE_CXX_COMPILER}" /I /Fonts/include
            @compiler-response-file-msvc.rsp)
    set_tests_properties(omnirefl.integration.compiler_response_file_msvc
        PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
else()
    set(_msvc_response_file FALSE)
    set(_compiler_response_file
        "${CMAKE_CURRENT_BINARY_DIR}/compiler-response-file.rsp")
    set(_compiler_response_nested_file
        "${CMAKE_CURRENT_BINARY_DIR}/compiler-response-file-nested.rsp")
    file(WRITE "${_compiler_response_file}"
        "@compiler-response-file-nested.rsp\n")
    file(WRITE "${_compiler_response_nested_file}"
        "-DOMNI_RESPONSE_FILE_EXPANDED\n"
        [=["-DOMNI_RESPONSE_TEXT=\"left right\""]=] "\n")

    add_test(NAME omnirefl.integration.compiler_response_file
        COMMAND $<TARGET_FILE:omni::tool>
            --resource-dir "${omnirefl_RESOURCE_DIR}"
            --log-level silent
            -o compiler-response-file.omnirefl.hpp
            -c "${CMAKE_CURRENT_LIST_DIR}/compiler_response_file.cpp"
            -- "${CMAKE_CXX_COMPILER}" -I /Fonts/include
            @compiler-response-file.rsp)
    set_tests_properties(omnirefl.integration.compiler_response_file PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()

add_test(NAME omnirefl.integration.response_file_after_compile_action
    COMMAND $<TARGET_FILE:omni::tool>
        --resource-dir "${omnirefl_RESOURCE_DIR}"
        --log-level silent
        -o compiler-response-file-after-action.omnirefl.hpp
        -c "${CMAKE_CURRENT_LIST_DIR}/compiler_response_file.cpp"
        -- "${CMAKE_CXX_COMPILER}"
        "${_omnirefl_cli_compile_source}"
        "@${_compiler_response_file}"
        "${CMAKE_CURRENT_LIST_DIR}/compiler_response_file.cpp")
set_tests_properties(omnirefl.integration.response_file_after_compile_action
    PROPERTIES
        FAIL_REGULAR_EXPRESSION
            "compiler source after `--` differs from omnirefl `-c`"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

set(_gnu_tokenization_response_file
    "${CMAKE_CURRENT_BINARY_DIR}/gnu-tokenization.rsp")
file(WRITE "${_gnu_tokenization_response_file}"
    "-DOMNI_RESPONSE_TOKENIZED='single quoted'\n"
    "-DOMNI_RESPONSE_TOKENIZED_SIZE=14\n")
add_test(NAME omnirefl.integration.response_file_gnu_tokenization
    COMMAND $<TARGET_FILE:omni::tool>
        --resource-dir "${omnirefl_RESOURCE_DIR}"
        --log-level silent
        -o gnu-tokenization.omnirefl.hpp
        -c "${CMAKE_CURRENT_LIST_DIR}/response_tokenization.cpp"
        -- clang++ "@${_gnu_tokenization_response_file}")
set_tests_properties(omnirefl.integration.response_file_gnu_tokenization
    PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

if(WIN32)
    set(_windows_tokenization_response_file
        "${CMAKE_CURRENT_BINARY_DIR}/windows-tokenization.rsp")
    file(WRITE "${_windows_tokenization_response_file}"
        "/DOMNI_RESPONSE_TOKENIZED='single'\n"
        "/DOMNI_RESPONSE_TOKENIZED_SIZE=9\n")
    add_test(NAME omnirefl.integration.response_file_windows_tokenization
        COMMAND $<TARGET_FILE:omni::tool>
            --resource-dir "${omnirefl_RESOURCE_DIR}"
            --log-level silent
            -o windows-tokenization.omnirefl.hpp
            -c "${CMAKE_CURRENT_LIST_DIR}/response_tokenization.cpp"
            -- clang-cl "@${_windows_tokenization_response_file}")
    set_tests_properties(omnirefl.integration.response_file_windows_tokenization
        PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

    add_test(NAME omnirefl.integration.response_file_windows_tokenization_uppercase
        COMMAND $<TARGET_FILE:omni::tool>
            --resource-dir "${omnirefl_RESOURCE_DIR}"
            --log-level silent
            -o windows-tokenization-uppercase.omnirefl.hpp
            -c "${CMAKE_CURRENT_LIST_DIR}/response_tokenization.cpp"
            -- CLANG-CL.EXE "@${_windows_tokenization_response_file}")
    set_tests_properties(
        omnirefl.integration.response_file_windows_tokenization_uppercase
        PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

    add_test(NAME omnirefl.integration.response_file_windows_driver_mode
        COMMAND $<TARGET_FILE:omni::tool>
            --resource-dir "${omnirefl_RESOURCE_DIR}"
            --log-level silent
            -o windows-tokenization-driver-mode.omnirefl.hpp
            -c "${CMAKE_CURRENT_LIST_DIR}/response_tokenization.cpp"
            -- clang --driver-mode=cl "@${_windows_tokenization_response_file}")
    set_tests_properties(
        omnirefl.integration.response_file_windows_driver_mode
        PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()

set(_driver_caller_dir "${CMAKE_CURRENT_BINARY_DIR}/driver-caller")
set(_driver_compiler_dir "${CMAKE_CURRENT_BINARY_DIR}/driver-compiler")
set(_driver_gcc_root "${_driver_compiler_dir}/driver-gcc")
set(_driver_gcc_version_dir
    "${_driver_gcc_root}/lib/gcc/x86_64-linux-gnu/99")
set(_driver_gcc_include_dir
    "${_driver_gcc_root}/x86_64-linux-gnu/include")
file(MAKE_DIRECTORY
    "${_driver_caller_dir}"
    "${_driver_compiler_dir}"
    "${_driver_gcc_version_dir}"
    "${_driver_gcc_include_dir}")
file(WRITE "${_driver_gcc_version_dir}/crtbegin.o" "")
file(WRITE "${_driver_gcc_include_dir}/omnirefl_driver_working_directory.h"
    "#define OMNI_DRIVER_WORKING_DIRECTORY 1\n")

function(_omnirefl_driver_working_directory_test name output)
    add_test(NAME "omnirefl.integration.${name}"
        COMMAND "${CMAKE_COMMAND}"
            -D "OMNIREFL=$<TARGET_FILE:omni::tool>"
            -D "RESOURCE_DIR=${omnirefl_RESOURCE_DIR}"
            -D "SOURCE=${CMAKE_CURRENT_LIST_DIR}/driver_working_directory.cpp"
            -D "CALLER_DIR=${_driver_caller_dir}"
            -D "COMPILER_DIR=${_driver_compiler_dir}"
            -D "OUTPUT=${output}"
            -D "DRIVER_ARGS=${ARGN}"
            -P
                "${CMAKE_CURRENT_LIST_DIR}/integration/expect_driver_working_directory.cmake")
endfunction()

_omnirefl_driver_working_directory_test(
    driver_working_directory
    driver-working-directory.omnirefl.hpp
    clang++
    -working-directory "${_driver_compiler_dir}"
    --target=x86_64-linux-gnu
    --gcc-toolchain=driver-gcc)

set(_driver_working_directory_response_file
    "${_driver_compiler_dir}/driver-working-directory.rsp")
file(WRITE "${_driver_working_directory_response_file}"
    "-working-directory\n"
    "\"${_driver_compiler_dir}\"\n"
    "--target=x86_64-linux-gnu\n"
    "--gcc-toolchain=driver-gcc\n")
_omnirefl_driver_working_directory_test(
    driver_working_directory_response_file
    driver-working-directory-response.omnirefl.hpp
    clang++ "@${_driver_working_directory_response_file}")

if("GNU" STREQUAL CMAKE_CXX_COMPILER_FRONTEND_VARIANT)
    add_test(NAME omnirefl.cli.overridden_separate_resource_dir
        COMMAND $<TARGET_FILE:omni::tool>
            --resource-dir "${omnirefl_RESOURCE_DIR}"
            --log-level silent
            -o overridden-resource-dir.omnirefl.hpp
            -c "${CMAKE_CURRENT_LIST_DIR}/cli_source.cpp"
            -- "${CMAKE_CXX_COMPILER}"
            -resource-dir ignored-driver-resource-dir)
    set_tests_properties(omnirefl.cli.overridden_separate_resource_dir
        PROPERTIES
            FAIL_REGULAR_EXPRESSION "ignored-driver-resource-dir"
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()

if(WIN32)
    add_test(NAME omnirefl.cli.overridden_separate_resource_dir_windows
        COMMAND $<TARGET_FILE:omni::tool>
            --resource-dir "${omnirefl_RESOURCE_DIR}"
            --log-level silent
            -o overridden-resource-dir-windows.omnirefl.hpp
            -c "${CMAKE_CURRENT_LIST_DIR}/cli_source.cpp"
            -- clang-cl -resource-dir ignored-driver-resource-dir-windows)
    set_tests_properties(omnirefl.cli.overridden_separate_resource_dir_windows
        PROPERTIES
            FAIL_REGULAR_EXPRESSION "ignored-driver-resource-dir-windows"
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()

add_test(NAME omnirefl.integration.compile_db_working_directory
    COMMAND ${CMAKE_COMMAND}
        -D "CCDB_QUERY=$<TARGET_FILE:omni::ccdb_query>"
        -D "OMNIREFL=$<TARGET_FILE:omni::tool>"
        -D "RESOURCE_DIR=${omnirefl_RESOURCE_DIR}"
        -D "CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        -D "MSVC_RESPONSE_FILE=${_msvc_response_file}"
        -D "ROOT=${CMAKE_CURRENT_BINARY_DIR}/integration/compile db directory"
        -P
            "${CMAKE_CURRENT_LIST_DIR}/integration/run_compile_db_working_directory.cmake")

if("17" IN_LIST _supported_cpp_standards)
    function(_omnirefl_negative_tool_run name source expected_diagnostics)
        set(_target "cpp_17.negative.${name}")
        set(_expected_message "${ARGV3}")
        set(_diagnostic_regex "${ARGV4}")
        set(_expected_message_2 "${ARGV5}")
        if("" STREQUAL "${_expected_message}")
            set(_expected_message "invalid reflection queries")
        endif()
        if("" STREQUAL "${_diagnostic_regex}")
            set(_diagnostic_regex ":[0-9]+:[0-9]+: reflection query")
        endif()

        add_executable(${_target} EXCLUDE_FROM_ALL "${source}")
        set_target_properties(${_target} PROPERTIES
            CXX_STANDARD 17
            CXX_STANDARD_REQUIRED YES
            CXX_EXTENSIONS NO
        )
        target_compile_definitions(${_target} PRIVATE CXX_STANDARD=17)
        target_link_libraries(${_target} PRIVATE omni::compat)
        omni_reflected_target(${_target})

        add_test(NAME "${_target}.run_omni"
            COMMAND ${CMAKE_COMMAND}
                -D "BUILD_DIR=${CMAKE_BINARY_DIR}"
                -D "TARGET=${_target}.omni"
                -D "EXPECTED_DIAGNOSTICS=${expected_diagnostics}"
                -D "EXPECTED_MESSAGE=${_expected_message}"
                -D "DIAGNOSTIC_REGEX=${_diagnostic_regex}"
                -D "EXPECTED_MESSAGE_2=${_expected_message_2}"
                -D "UNEXPECTED_MESSAGE=${ARGV6}"
                -P "${CMAKE_CURRENT_LIST_DIR}/expect_negative_tool_run.cmake")
    endfunction()

    function(_omnirefl_diagnostic_tool_run name source expected_message)
        set(_target "cpp_17.diagnostic.${name}")
        set(_expected_message_2 "${ARGV3}")
        set(_log_level "${ARGV4}")
        set(_expected_matches "${ARGV5}")
        set(_expected_message_3 "${ARGV6}")
        if("" STREQUAL "${_log_level}")
            set(_log_level info)
        endif()

        add_executable(${_target} EXCLUDE_FROM_ALL "${source}")
        set_target_properties(${_target} PROPERTIES
            CXX_STANDARD 17
            CXX_STANDARD_REQUIRED YES
            CXX_EXTENSIONS NO
        )
        target_compile_definitions(${_target} PRIVATE CXX_STANDARD=17)
        target_link_libraries(${_target} PRIVATE
            GTest::GTest
            gtest_main
            omni::compat)
        omni_reflected_target(${_target} LOG_LEVEL ${_log_level})

        add_test(NAME "${_target}.run_omni"
            COMMAND ${CMAKE_COMMAND}
                -D "BUILD_DIR=${CMAKE_BINARY_DIR}"
                -D "TARGET=${_target}.omni"
                -D "EXPECTED_MESSAGE=${expected_message}"
                -D "EXPECTED_MESSAGE_2=${_expected_message_2}"
                -D "EXPECTED_MATCHES=${_expected_matches}"
                -D "EXPECTED_MESSAGE_3=${_expected_message_3}"
                -P "${CMAKE_CURRENT_LIST_DIR}/expect_tool_run.cmake")

        add_test(NAME "${_target}.build"
            COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}"
                -t "${_target}" --parallel)
        set_tests_properties("${_target}.build" PROPERTIES
            DEPENDS "${_target}.run_omni")

        if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
            add_test(NAME "${_target}" COMMAND ${_target})
            set_tests_properties("${_target}" PROPERTIES
                DEPENDS "${_target}.build")
        endif()
    endfunction()

    # Keep unresolved compile-time targets available without building them in
    # package tests. Their tool-run diagnostics remain covered.
    function(_omnirefl_disable_diagnostic_build name)
        set(_target "cpp_17.diagnostic.${name}")
        set_tests_properties("${_target}.build" PROPERTIES DISABLED TRUE)

        if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
            set_tests_properties("${_target}" PROPERTIES DISABLED TRUE)
        endif()
    endfunction()

    _omnirefl_negative_tool_run(
        "query_out_of_scope"
        negative/query_out_of_scope.cpp
        1)
    _omnirefl_negative_tool_run(
        "query_non_template_visitor"
        negative/query_non_template_visitor.cpp
        2
        "invalid reflection queries"
        ":[0-9]+:[0-9]+: reflection query"
        "call stack:")
    _omnirefl_negative_tool_run(
        "query_lambda_deduced_return"
        negative/query_lambda_deduced_return.cpp
        2
        "invalid reflection queries"
        ":[0-9]+:[0-9]+: reflection query"
        "call stack:")
    _omnirefl_negative_tool_run(
        "query_functions_out_of_scope"
        negative/query_functions_out_of_scope.cpp
        2)
    _omnirefl_negative_tool_run(
        "query_function_metadata_out_of_scope"
        negative/query_function_metadata_out_of_scope.cpp
        4)
    _omnirefl_negative_tool_run(
        "query_multiple"
        negative/query_multiple.cpp
        4)
    _omnirefl_negative_tool_run(
        "query_aliases_out_of_scope"
        negative/query_aliases_out_of_scope.cpp
        5
        "invalid reflection queries"
        ":[0-9]+:[0-9]+: reflection query 'omni::(meta_t|binding_t)'")
    _omnirefl_negative_tool_run(
        "unsupported_arguments"
        negative/unsupported_arguments.cpp
        4
        "invalid reflected_call arguments"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "partial_specialization"
        negative/partial_specialization.cpp
        1
        "partial template specialization"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "incomplete_types"
        negative/incomplete_types.cpp
        3
        "forward declarations without definitions"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "definition_after_use"
        negative/definition_after_use.cpp
        1
        "definition appears later in the translation unit"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "composed_definition_after_use"
        negative/composed_definition_after_use.cpp
        1
        "definition appears later in the translation unit"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "tuple_apply_definition_after_use"
        negative/tuple_apply_definition_after_use.cpp
        1
        "definition appears later in the translation unit"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_diagnostic_tool_run(
        "composed_reflected_call"
        regressions/composed_reflected_call.cpp
        "reflected types: 1")
    _omnirefl_negative_tool_run(
        "incomplete_template_callstack"
        negative/incomplete_template_callstack.cpp
        1
        "instantiated from"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "local_and_unnamed_types"
        negative/local_and_unnamed_types.cpp
        3
        "local types are not supported"
        ":[0-9]+:[0-9]+: reflected_call argument"
        "unnamed types are not supported")
    _omnirefl_negative_tool_run(
        "unfixed_enum"
        negative/unfixed_enum.cpp
        1
        "enum cannot be forward-declared"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "explicit_specialization"
        negative/explicit_specialization.cpp
        1
        "explicit specializations are not supported"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "nested_template_parent"
        negative/nested_template_parent.cpp
        1
        "records nested inside template records are not supported"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "query_and_unsupported_argument"
        negative/query_and_unsupported_argument.cpp
        2
        "invalid reflection queries"
        ":[0-9]+:[0-9]+: (reflection query|reflected_call argument)"
        "invalid reflected_call arguments")
    # TODO(high): Add error-tolerant instrumentation parsing. When Clang can
    # recover a partial AST, inspect it and report useful reflection errors
    # before failing the run. These cases currently stop while building the AST.
    set_tests_properties(
        cpp_17.negative.query_out_of_scope.run_omni
        cpp_17.negative.query_non_template_visitor.run_omni
        cpp_17.negative.query_lambda_deduced_return.run_omni
        cpp_17.negative.query_functions_out_of_scope.run_omni
        cpp_17.negative.incomplete_types.run_omni
        cpp_17.negative.definition_after_use.run_omni
        cpp_17.negative.query_and_unsupported_argument.run_omni
        PROPERTIES DISABLED TRUE)
    _omnirefl_negative_tool_run(
        "non_template_nested_in_template"
        negative/non_template_nested_in_template.cpp
        1
        "records nested inside template records are not supported"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_negative_tool_run(
        "virtual_bases"
        negative/virtual_bases.cpp
        4
        "records with virtual bases are not supported"
        ":[0-9]+:[0-9]+: reflected_call argument")
    _omnirefl_diagnostic_tool_run(
        "reflected_dependency_unnamed_nested"
        diagnostic_run/reflected_dependency_unnamed_nested.cpp
        "unsupported reflection dependency .* skipped")
    # todo(high): add a diagnostic test for a record with `external_type *` when
    # only `struct external_type;` is visible. Best-effort reflection must
    # succeed, skip the non-reflectable dependency without a tool error, and
    # emit a warning.
    _omnirefl_diagnostic_tool_run(
        "std_public_base"
        diagnostic_run/std_public_base.cpp
        "standard-library public base 'std::enable_shared_from_this"
        ""
        warning)
    _omnirefl_diagnostic_tool_run(
        "unsupported_public_base"
        diagnostic_run/unsupported_public_base.cpp
        "unsupported public base dependency .* skipped"
        "Inherited fields from this base will not be reflected")
    _omnirefl_diagnostic_tool_run(
        "partial_specialization_does_not_prune_primary"
        regressions/partial_specialization_does_not_prune_primary.cpp
        "partial template specializations are not supported"
        "reflected types: 2")
    _omnirefl_diagnostic_tool_run(
        "partial_specialization_base_collision"
        regressions/partial_specialization_base_collision.cpp
        "unsupported public base dependency"
        "reflected types: 3")
    _omnirefl_diagnostic_tool_run(
        "skipped_dependency_prunes_orphans"
        regressions/skipped_dependency_prunes_orphans.cpp
        "partial template specializations are not supported"
        "reflected types: 1")
    _omnirefl_diagnostic_tool_run(
        "private_nested_type_is_reflectable"
        regressions/private_nested_type_is_reflectable.cpp
        "reflected types: 2")
    _omnirefl_diagnostic_tool_run(
        "private_nested_type_through_wrappers"
        regressions/private_nested_type_through_wrappers.cpp
        "reflected types: 4")
    _omnirefl_diagnostic_tool_run(
        "public_nested_in_private_parent"
        regressions/public_nested_in_private_parent.cpp
        "reflected types:")
    _omnirefl_disable_diagnostic_build(
        "public_nested_in_private_parent")
    _omnirefl_diagnostic_tool_run(
        "private_nested_type_through_public_base"
        regressions/private_nested_type_through_public_base.cpp
        "reflected types:")
    _omnirefl_disable_diagnostic_build(
        "private_nested_type_through_public_base")
    _omnirefl_diagnostic_tool_run(
        "public_nested_direct_input"
        regressions/public_nested_direct_input.cpp
        "reflected types: 2")
    _omnirefl_diagnostic_tool_run(
        "variant_named_record_is_reflected"
        regressions/variant_named_record_is_reflected.cpp
        "reflected types:")
    _omnirefl_diagnostic_tool_run(
        "deprecated_public_field"
        regressions/deprecated_public_field.cpp
        "reflected types: 1")
    target_compile_options(
        cpp_17.diagnostic.deprecated_public_field PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Werror=deprecated-declarations>
        $<$<CXX_COMPILER_ID:MSVC>:/we4996>)
    _omnirefl_disable_diagnostic_build(
        "deprecated_public_field")
    _omnirefl_diagnostic_tool_run(
        "virtual_base_dependency"
        diagnostic_run/virtual_base_dependency.cpp
        "records with virtual bases are not supported"
        "::virtual_dependency' skipped"
        warning
        2
        "template_virtual_dependency<int>' skipped")
    _omnirefl_diagnostic_tool_run(
        "incomplete_alias_dependency"
        diagnostic_run/incomplete_alias_dependency.cpp
        "skipped: template specialization has an incomplete type argument"
        ""
        warning)
    _omnirefl_diagnostic_tool_run(
        "skipped_default_initializer"
        diagnostic_run/skipped_default_initializer.cpp
        "default value for field .*record::field' skipped"
        "default value for field .*record::expanded' skipped"
        warning)
    _omnirefl_diagnostic_tool_run(
        "skipped_overloaded_method"
        diagnostic_run/skipped_overloaded_method.cpp
        "overloaded public member function .*record::read' skipped"
        "overload resolution is not supported"
        warning
        1)
    _omnirefl_diagnostic_tool_run(
        "skipped_inherited_overloaded_method"
        diagnostic_run/skipped_inherited_overloaded_method.cpp
        "overloaded public member function .*record::read' skipped"
        "overload resolution is not supported"
        warning
        1)
    _omnirefl_diagnostic_tool_run(
        "skipped_implicit_overloaded_method"
        diagnostic_run/skipped_implicit_overloaded_method.cpp
        "overloaded public member function .*record::operator=' skipped"
        "overload resolution is not supported"
        warning
        1)
    _omnirefl_diagnostic_tool_run(
        "undeduced_member_return"
        diagnostic_run/undeduced_member_return.cpp
        "return dependency of 'diagnostic_undeduced_return::record::make' skipped at .*undeduced_member_return.cpp:[0-9]+:[0-9]+"
        "function definition is unavailable for return-type deduction"
        warning
        1)
    _omnirefl_diagnostic_tool_run(
        "local_member_return"
        diagnostic_run/local_member_return.cpp
        "unsupported reflection dependency '.*result' skipped"
        "function-local types cannot be forward-declared for generated metadata"
        warning
        1)
    _omnirefl_diagnostic_tool_run(
        "lazy_specialization_dependency"
        diagnostic_run/lazy_specialization_dependency.cpp
        "explicit template specializations are not supported"
        "partial template specializations are not supported"
        warning)
    _omnirefl_diagnostic_tool_run(
        "lazy_virtual_base_dependency"
        diagnostic_run/lazy_virtual_base_dependency.cpp
        "records with virtual bases are not supported"
        ""
        warning)
    # TODO: Enable this detection case if dependency traversal gains a general
    # bound that does not reject useful finite alias chains.
    _omnirefl_diagnostic_tool_run(
        "unbounded_alias_dependency"
        diagnostic_run/unbounded_alias_dependency.cpp
        "dependency alias expansion limit reached")
    _omnirefl_disable_diagnostic_build(
        "unbounded_alias_dependency")
    set_tests_properties(
        cpp_17.diagnostic.unbounded_alias_dependency.run_omni
        PROPERTIES DISABLED TRUE)
    _omnirefl_diagnostic_tool_run(
        "anonymous_union_members"
        regressions/anonymous_union_members.cpp
        "unsupported reflection dependency")
    _omnirefl_disable_diagnostic_build(
        "anonymous_union_members")
    _omnirefl_diagnostic_tool_run(
        "ccdb_backslash_definition"
        ccdb_backslash_definition.cpp
        "reflected types:")
    target_compile_definitions(
        cpp_17.diagnostic.ccdb_backslash_definition PRIVATE
        "OMNI_OPTION_TEXT=R\"(left\\right)\"")

    function(_omnirefl_driver_option cpp_standard name selector)
        set(_target "cpp_${cpp_standard}.driver_option.${name}")
        add_library(${_target} STATIC EXCLUDE_FROM_ALL
            driver_option_fidelity.cpp)
        set_target_properties(${_target} PROPERTIES
            CXX_STANDARD ${cpp_standard}
            CXX_STANDARD_REQUIRED YES
            CXX_EXTENSIONS NO)
        target_compile_definitions(${_target} PRIVATE "${selector}=1")
        target_compile_options(${_target} PRIVATE ${ARGN})
        omni_reflected_target(${_target})

        add_test(NAME "${_target}.run_omni"
            COMMAND ${CMAKE_COMMAND}
                -D "BUILD_DIR=${CMAKE_BINARY_DIR}"
                -D "TARGET=${_target}.omni"
                -D "EXPECTED_MESSAGE=reflected types: 0"
                -P "${CMAKE_CURRENT_LIST_DIR}/expect_tool_run.cmake")

        add_test(NAME "${_target}.build"
            COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}"
                -t "${_target}" --parallel)
        set_tests_properties("${_target}.build" PROPERTIES
            DEPENDS "${_target}.run_omni")
    endfunction()

    if("GNU" STREQUAL CMAKE_CXX_COMPILER_FRONTEND_VARIANT)
        include(CheckCXXCompilerFlag)
        check_cxx_compiler_flag(-fopenmp _omnirefl_has_fopenmp)

        _omnirefl_driver_option(
            17 imacros OMNI_DRIVER_IMACROS
            -imacros "${CMAKE_CURRENT_LIST_DIR}/driver_imacros_config.h")
        # MinGW accepts -pthread but exposes no frontend macro or AST
        # difference that this fidelity test can assert.
        if(NOT WIN32)
            _omnirefl_driver_option(17 pthread OMNI_DRIVER_PTHREAD -pthread)
        endif()
        if(_omnirefl_has_fopenmp)
            _omnirefl_driver_option(17 openmp OMNI_DRIVER_OPENMP -fopenmp)
        endif()
        _omnirefl_driver_option(
            17 no_exceptions OMNI_DRIVER_NO_EXCEPTIONS -fno-exceptions)
        _omnirefl_driver_option(17 no_rtti OMNI_DRIVER_NO_RTTI -fno-rtti)
        _omnirefl_driver_option(
            17 short_wchar OMNI_DRIVER_SHORT_WCHAR -fshort-wchar)
        _omnirefl_driver_option(
            17 unsigned_char OMNI_DRIVER_UNSIGNED_CHAR -funsigned-char)
        _omnirefl_driver_option(
            17 pack_struct OMNI_DRIVER_PACK_STRUCT -fpack-struct=1)
        _omnirefl_driver_option(
            17 no_operator_names OMNI_DRIVER_NO_OPERATOR_NAMES
            -fno-operator-names)
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|i.86|x86_64)$")
            _omnirefl_driver_option(17 avx2 OMNI_DRIVER_AVX2 -mavx2)
        endif()
        _omnirefl_driver_option(
            17 no_access_control OMNI_DRIVER_NO_ACCESS_CONTROL
            -fno-access-control)
        _omnirefl_driver_option(
            17 no_sized_deallocation OMNI_DRIVER_NO_SIZED_DEALLOCATION
            -fno-sized-deallocation)
    endif()

    foreach(_target IN ITEMS
            regression_ccdb_output_suffix
            myregression_ccdb_output_suffix)
        add_executable(${_target} EXCLUDE_FROM_ALL
            "${omnirefl_PROJECTS_DIR}/tests/smoke/main.cpp")
        set_target_properties(${_target} PROPERTIES
            CXX_STANDARD 17
            CXX_STANDARD_REQUIRED YES
            CXX_EXTENSIONS NO)
        target_link_libraries(${_target} PRIVATE
            GTest::GTest
            gtest_main
            omni::compat)
        target_include_directories(${_target} PRIVATE
            "${omnirefl_PROJECTS_DIR}/tests")
        omni_reflected_target(${_target} LOG_LEVEL warning)
    endforeach()

    add_test(NAME "cpp_17.diagnostic.ccdb_output_suffix.run_omni"
        COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}"
            -t "regression_ccdb_output_suffix.omni" --parallel 1)

    add_test(NAME "cpp_17.diagnostic.ccdb_output_suffix.build"
        COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}"
            -t "regression_ccdb_output_suffix" --parallel)
    set_tests_properties(
        "cpp_17.diagnostic.ccdb_output_suffix.build"
        PROPERTIES
            DEPENDS "cpp_17.diagnostic.ccdb_output_suffix.run_omni")

    if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
        add_test(NAME "cpp_17.diagnostic.ccdb_output_suffix"
            COMMAND regression_ccdb_output_suffix)
        set_tests_properties(
            "cpp_17.diagnostic.ccdb_output_suffix"
            PROPERTIES
                DEPENDS "cpp_17.diagnostic.ccdb_output_suffix.build")
    endif()
endif()

if("20" IN_LIST _supported_cpp_standards)
    if("GNU" STREQUAL CMAKE_CXX_COMPILER_FRONTEND_VARIANT)
        include(CheckCXXCompilerFlag)
        check_cxx_compiler_flag(-fno-char8_t _omnirefl_has_fno_char8_t)
        if(_omnirefl_has_fno_char8_t)
            _omnirefl_driver_option(
                20 no_char8_t OMNI_DRIVER_NO_CHAR8_T -fno-char8_t)
        endif()
    endif()

    set(_constrained_template_target
        "cpp_20.negative.constrained_primary_template")
    add_executable(${_constrained_template_target} EXCLUDE_FROM_ALL
        negative/constrained_primary_template.cpp)
    set_target_properties(${_constrained_template_target} PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO)
    target_link_libraries(${_constrained_template_target} PRIVATE omni::compat)
    omni_reflected_target(${_constrained_template_target} LOG_LEVEL warning)

    add_test(NAME "${_constrained_template_target}.run_omni"
        COMMAND ${CMAKE_COMMAND}
            -D "BUILD_DIR=${CMAKE_BINARY_DIR}"
            -D "TARGET=${_constrained_template_target}.omni"
            -D "EXPECTED_DIAGNOSTICS=2"
            -D "EXPECTED_MESSAGE=constrained templates are not supported"
            -D "DIAGNOSTIC_REGEX=:[0-9]+:[0-9]+: reflected_call argument"
            -P "${CMAKE_CURRENT_LIST_DIR}/expect_negative_tool_run.cmake")
endif()

message(VERBOSE "omnirefl: supported C++ standards (from CMAKE_CXX_COMPILE_FEATURES): ${_supported_cpp_standards}")

add_subdirectory(aggregate_into)
add_subdirectory(reflected)

foreach(cpp_standard IN LISTS _supported_cpp_standards)
    set(cpp_prefix "cpp_${cpp_standard}")

    set(_static_odr_tgt "${cpp_prefix}.test.static_odr")
    add_library(${_static_odr_tgt} STATIC test_static_odr.cpp)
    set_target_properties(${_static_odr_tgt} PROPERTIES
        CXX_STANDARD ${cpp_standard}
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO
    )

    target_compile_definitions(${_static_odr_tgt} PRIVATE CXX_STANDARD=${cpp_standard})
    target_link_libraries(${_static_odr_tgt} PRIVATE GTest::GTest omni::compat)
    omni_reflected_target(${_static_odr_tgt})

    set(_test_tgt "${cpp_prefix}.test")
    set(_test_sources
        test_main.cpp
        aggregate_into/test.cpp
        binding_metadata_test.cpp
        dependency_alias_depth_test.cpp
        dependent_types_test.cpp
        function_metadata_test.cpp
        static_members_test.cpp
        regressions/nested_template_field_name.cpp
        interface_test.cpp
        "${omnirefl_PROJECTS_DIR}/tests/smoke/main.cpp"
        packed_field_test.cpp
        "${omnirefl_PROJECTS_DIR}/benchmarks/instrumentation/baseline_test.cpp"
    )

    add_executable(${_test_tgt} ${_test_sources})

    set_target_properties(${_test_tgt} PROPERTIES
        CXX_STANDARD ${cpp_standard}
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO
    )

    target_compile_definitions(${_test_tgt} PRIVATE CXX_STANDARD=${cpp_standard})
    target_link_libraries(${_test_tgt} PRIVATE GTest::GTest omni::compat ${_static_odr_tgt})
    target_include_directories(${_test_tgt} PRIVATE
        "${omnirefl_PROJECTS_DIR}/tests")
    omni_reflected_target(${_test_tgt})

    add_test(NAME "${cpp_prefix}.test.run_omni"
        COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}" -t "${_test_tgt}.omni")

    add_test(NAME "${cpp_prefix}.test.build"
        COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}" -t "${_test_tgt}" --parallel)

    set_tests_properties("${cpp_prefix}.test.build" PROPERTIES
        DEPENDS "${cpp_prefix}.test.run_omni")

    if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
        add_test(NAME "${cpp_prefix}.test" COMMAND ${_test_tgt})
        set_tests_properties("${cpp_prefix}.test" PROPERTIES
            DEPENDS "${cpp_prefix}.test.build")
    endif()
endforeach()

foreach(_cpp_standard IN ITEMS 11 23)
    if(NOT "${_cpp_standard}" IN_LIST _supported_cpp_standards)
        continue()
    endif()
    foreach(_case IN ITEMS test ordering direct_reflected_call_args wrapper include_order
            reverse_include_order multiple_lists protocol)
        set(_target "cpp_${_cpp_standard}.dependency_exclusions.${_case}")
        if("reverse_include_order" STREQUAL "${_case}")
            set(_source include_order)
        else()
            set(_source "${_case}")
        endif()
        add_executable(${_target} EXCLUDE_FROM_ALL
            "dependency_exclusions/${_source}.cpp")
        if("reverse_include_order" STREQUAL "${_case}")
            target_compile_definitions(${_target} PRIVATE EXCLUSIONS_FIRST=1)
        endif()
        set_target_properties(${_target} PROPERTIES
            CXX_STANDARD ${_cpp_standard}
            CXX_STANDARD_REQUIRED YES
            CXX_EXTENSIONS NO)
        target_link_libraries(${_target} PRIVATE GTest::GTest gtest_main omni::compat)
        omni_reflected_target(${_target} LOG_LEVEL info)

        if("direct_reflected_call_args" STREQUAL "${_case}")
            add_test(NAME "${_target}.reject_immediate"
                COMMAND ${CMAKE_COMMAND}
                    -D "BUILD_DIR=${CMAKE_BINARY_DIR}"
                    -D "TARGET=${_target}.omni"
                    -D "EXPECTED_DIAGNOSTICS=4"
                    -D "EXPECTED_MESSAGE=metadata generation is disabled by omni::tweaks::skip_metadata"
                    -D "EXPECTED_MESSAGE_2=metadata skip requested at"
                    -D "DIAGNOSTIC_REGEX=:[0-9]+:[0-9]+: reflected_call argument"
                    -P "${CMAKE_CURRENT_LIST_DIR}/expect_negative_tool_run.cmake")
            continue()
        endif()

        if("test" STREQUAL "${_case}" OR "wrapper" STREQUAL "${_case}"
                OR "include_order" STREQUAL "${_source}")
            set(_exclusion_file exclusions.hpp)
            set(_expected_types
                "struct dependency_exclusions::opaque"
                "dependency_exclusions::view (primary template)"
                "dependency_exclusions::buffer (primary template)"
                "enum dependency_exclusions::excluded_color")
        elseif("multiple_lists" STREQUAL "${_case}")
            set(_exclusion_file multiple_lists.cpp)
            set(_expected_types
                "struct multiple_exclusions::first"
                "struct multiple_exclusions::second"
                "multiple_exclusions::view (primary template)")
        elseif("protocol" STREQUAL "${_case}")
            set(_exclusion_file protocol.cpp)
            set(_expected_types
                "struct exclusion_protocol::dictionary"
                "exclusion_protocol::wrapper (primary template)"
                "exclusion_protocol::virtual_wrapper (primary template)"
                "exclusion_protocol::inherited_wrapper (primary template)"
                "struct exclusion_protocol::private_wrapper"
                "struct exclusion_protocol::exposed_wrapper"
                "struct exclusion_protocol::ambiguous_wrapper")
        else()
            set(_exclusion_file ordering.cpp)
            set(_expected_types
                "struct exclusion_ordering::discovered"
                "struct exclusion_ordering::excluded")
        endif()
        add_test(NAME "${_target}.build"
            COMMAND ${CMAKE_COMMAND}
                -D "BUILD_DIR=${CMAKE_BINARY_DIR}"
                -D "TARGET=${_target}"
                -D "HEADER_DIR=${CMAKE_CURRENT_BINARY_DIR}/omni_${_target}"
                -D "EXCLUSION_FILE=${_exclusion_file}"
                -D "EXPECTED_TYPES=${_expected_types}"
                -P "${CMAKE_CURRENT_LIST_DIR}/dependency_exclusions/expect_exclusions.cmake")
        if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
            add_test(NAME "${_target}" COMMAND ${_target})
            set_tests_properties("${_target}" PROPERTIES
                DEPENDS "${_target}.build")
        endif()
    endforeach()
endforeach()
