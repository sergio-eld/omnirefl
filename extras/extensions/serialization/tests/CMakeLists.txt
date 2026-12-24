if(OMNI_TEST_SUITE STREQUAL "smoke")
    add_subdirectory(smoke)
    return()
endif()

# Exercise the patch helper shipped with the selected source or installed package.
if(DEFINED omnirefl_DIR)
    set(_serialization_patch_script
        "${omnirefl_DIR}/components/serialization/patch_c4core_span.cmake")
else()
    set(_serialization_patch_script
        "${omnirefl_SOURCE_DIR}/extensions/serialization/patch_c4core_span.cmake")
endif()
add_test(NAME omnirefl.serialization.patch_reapplication
    COMMAND "${CMAKE_COMMAND}"
        "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/patch-test"
        "-DPATCH_SCRIPT=${_serialization_patch_script}"
        -P "${CMAKE_CURRENT_LIST_DIR}/apply_patch.cmake")

if(NOT TARGET json_model)
    add_subdirectory("${omnirefl_PROJECTS_DIR}/extensions/serialization/model"
        json_model)
endif()

get_target_property(_patched_ryml ryml::ryml OMNIREFL_PATCHED_RYML)
foreach(_standard IN LISTS _supported_cpp_standards)
    set(_test_target "cpp_${_standard}.json_ryml.test")
    add_executable(${_test_target} smoke/main.cpp smoke/scalar_roots.cpp
        smoke/custom_mapping.cpp serialization.cpp scalar_roots.cpp
        keep_nulls.cpp sequence_roots.cpp associative_keys.cpp variant_mapping.cpp
        json_mapping.cpp alias_mapping.cpp name_overrides.cpp to_record.cpp to_enum.cpp to_range.cpp
        string_mapping.cpp
        container_discovery.cpp optional_mapping.cpp type_mapping.cpp
        compositors.cpp composed_deserialization.cpp
        diagnostics.cpp inplace.cpp)
    set_target_properties(${_test_target} PROPERTIES
        OUTPUT_NAME "json_ryml_test_cpp_${_standard}")

    # Keep these tests free of forced generated headers and instrumentation.
    set(_core_target "cpp_${_standard}.json_ryml.test.core")
    add_executable(${_core_target} core.cpp with_diagnostics.cpp
        "${omnirefl_PROJECTS_DIR}/extensions/common/tests/static_string.cpp"
        "${omnirefl_PROJECTS_DIR}/extensions/common/tests/expect.cpp")
    set_target_properties(${_core_target} PROPERTIES
        OUTPUT_NAME "json_ryml_test_core_cpp_${_standard}")
    set_target_properties(${_test_target} ${_core_target} PROPERTIES
        CXX_STANDARD ${_standard}
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO)
    # Exercise serialization and parser recovery without exceptions.
    # FIXME: [external] tl::optional 1.1.0 unconditionally throws in value().
    # Under -fno-exceptions, Clang 6 rejects these bodies even when unused.
    # Omit this test-only flag on Clang 6 until upstream guards the throws;
    # all test cases remain enabled, and no flags propagate to consumers.
    # https://github.com/TartanLlama/optional/issues/56
    if("GNU" STREQUAL CMAKE_CXX_COMPILER_FRONTEND_VARIANT
        AND NOT ("Clang" STREQUAL CMAKE_CXX_COMPILER_ID
            AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 6
            AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 7))
        target_compile_options(${_test_target} PRIVATE -fno-exceptions)
        target_compile_options(${_core_target} PRIVATE -fno-exceptions)
    endif()
    target_link_libraries(${_test_target} PRIVATE
        gtest_main omni::serialization json_model)
    target_link_libraries(${_core_target} PRIVATE gtest_main omni::serialization)
    if(_patched_ryml)
        target_compile_definitions(${_core_target} PRIVATE OMNIREFL_PATCHED_RYML)
    endif()
    target_include_directories(${_test_target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}")
    omni_reflected_target(${_test_target})
    if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
        add_test(NAME ${_test_target} COMMAND ${_test_target})
        add_test(NAME ${_core_target} COMMAND ${_core_target})
    endif()

endforeach()

# Dispatch and policy regressions have their own executable so iterations
# need not rebuild all serialization test sources.
set(_serialization_dispatch_pool "")
if(_OMNI_CI_RUN AND CMAKE_GENERATOR MATCHES "Ninja"
    AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Recursive dispatch fixtures can require several GB per GCC invocation.
    # Share one compile slot across standards while other targets stay parallel.
    set(_serialization_dispatch_pool serialization_dispatch)
    set_property(GLOBAL APPEND PROPERTY JOB_POOLS
        "${_serialization_dispatch_pool}=1")
endif()
foreach(_standard IN LISTS _supported_cpp_standards)
    set(_dispatch_target "cpp_${_standard}.json_ryml.test.dispatch")
    add_executable(${_dispatch_target} dispatch.cpp mapping_policy.cpp)
    set_target_properties(${_dispatch_target} PROPERTIES
        OUTPUT_NAME "json_ryml_test_dispatch_cpp_${_standard}"
        CXX_STANDARD ${_standard}
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO)
    target_link_libraries(${_dispatch_target} PRIVATE
        gtest_main omni::serialization)
    if(_serialization_dispatch_pool)
        set_property(TARGET ${_dispatch_target} PROPERTY JOB_POOL_COMPILE
            "${_serialization_dispatch_pool}")
    endif()
    omni_reflected_target(${_dispatch_target})
    if(CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME)
        add_test(NAME ${_dispatch_target} COMMAND ${_dispatch_target})
    endif()
endforeach()

# These targets compile only when CTest requests the expected failure.
foreach(_standard IN LISTS _supported_cpp_standards)
    set(_negative_cases missing_mapping ambiguous_variant
        fundamental_reader fundamental_writer
        overlapping_enum_aliases duplicate_enum_alias_keys
        nonstatic_enum_alias_key nonstatic_enum_alias
        enum_alias_primary_collision enum_alias_override_collision
        enum_alias_bound_collision enum_alias_unknown_target
        duplicate_dictionary_lookup nonstatic_record_override
        duplicate_record_override_keys overlapping_record_overrides
        nonstatic_record_alias record_alias_primary_collision
        record_alias_bound_collision)
    if(_standard GREATER_EQUAL 14)
        list(APPEND _negative_cases conflicting_mapping)
    endif()
    foreach(_case IN LISTS _negative_cases)
        set(_target "cpp_${_standard}.negative.serialization.${_case}")
        add_executable(${_target} EXCLUDE_FROM_ALL "negative/${_case}.cpp")
        set_target_properties(${_target} PROPERTIES
            CXX_STANDARD ${_standard}
            CXX_STANDARD_REQUIRED YES
            CXX_EXTENSIONS NO)
        target_link_libraries(${_target} PRIVATE omni::serialization)
        # Policy-only failures must be checked by the native compiler.
        if(_case STREQUAL "missing_mapping"
            OR _case STREQUAL "fundamental_reader"
            OR _case STREQUAL "fundamental_writer"
            OR _case STREQUAL "ambiguous_variant"
            OR _case STREQUAL "conflicting_mapping"
            OR _case STREQUAL "enum_alias_bound_collision"
            OR _case STREQUAL "enum_alias_unknown_target"
            OR _case STREQUAL "record_alias_bound_collision"
            OR _case STREQUAL "duplicate_dictionary_lookup")
            omni_reflected_target(${_target})
        endif()
        if(_case STREQUAL "enum_alias_bound_collision"
            OR _case STREQUAL "enum_alias_unknown_target"
            OR _case STREQUAL "record_alias_bound_collision")
            target_compile_definitions(${_target} PRIVATE NDEBUG)
        endif()
        if(_case STREQUAL "missing_mapping")
            set(_message "No node mapping: specialize")
        elseif(_case STREQUAL "fundamental_reader")
            set(_message
                "Use local select_mapping for custom fundamental type reads")
        elseif(_case STREQUAL "fundamental_writer")
            set(_message
                "Use local select_mapping for custom fundamental type writes")
        elseif(_case STREQUAL "ambiguous_variant")
            set(_message "Ambiguous variant alternatives")
        elseif(_case STREQUAL "overlapping_enum_aliases"
            OR _case STREQUAL "enum_alias_primary_collision"
            OR _case STREQUAL "enum_alias_override_collision")
            set(_message "Enum names and aliases must not overlap")
        elseif(_case STREQUAL "enum_alias_bound_collision"
            OR _case STREQUAL "enum_alias_unknown_target")
            set(_message
                "Enum policy keys or aliases conflict with enumerators")
        elseif(_case STREQUAL "duplicate_dictionary_lookup")
            set(_message "Dictionary keys must be unique")
        elseif(_case STREQUAL "duplicate_enum_alias_keys")
            set(_message "Enum alias keys must be unique")
        elseif(_case STREQUAL "nonstatic_record_override")
            set(_message
                "Record name overrides require static-string keys and values")
        elseif(_case STREQUAL "duplicate_record_override_keys")
            set(_message "Record override keys must be unique")
        elseif(_case STREQUAL "overlapping_record_overrides")
            set(_message "Record names and aliases must not overlap")
        elseif(_case STREQUAL "record_alias_primary_collision")
            set(_message "Record names and aliases must not overlap")
        elseif(_case STREQUAL "nonstatic_record_alias")
            set(_message
                "Record aliases require pairs of static-string keys and alias tuples")
        elseif(_case STREQUAL "record_alias_bound_collision")
            set(_message "Record policy keys or aliases conflict with members")
        elseif(_case STREQUAL "nonstatic_enum_alias_key"
            OR _case STREQUAL "nonstatic_enum_alias")
            set(_message
                "Enum aliases require pairs of static-string keys and alias tuples")
        else()
            set(_message "Specialize either cp::to_type_t or cp::to_type, not both")
        endif()
        add_test(NAME "${_target}.build"
            COMMAND "${CMAKE_COMMAND}"
                "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
                "-DTARGET=${_target}"
                "-DEXPECTED_MESSAGE=${_message}"
                -P "${omnirefl_PROJECTS_DIR}/tests/tool/expect_compile_failure.cmake")
        # A build must not race another CTest build in the same configured tree.
        set_tests_properties("${_target}.build" PROPERTIES RUN_SERIAL TRUE)
    endforeach()
endforeach()
