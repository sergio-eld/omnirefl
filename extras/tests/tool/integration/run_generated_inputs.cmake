set(EXECUTABLES generated_inputs)
set(REQUIRED_REFLECTION_STEMS main)
include("${CMAKE_CURRENT_LIST_DIR}/run_project.cmake")

# Force reflection alone must also regenerate its missing input header.
file(REMOVE "${ROOT}/model.hpp")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${ROOT}"
        --target generated_inputs.omni.force --parallel
    RESULT_VARIABLE force_result
    OUTPUT_VARIABLE force_out
    ERROR_VARIABLE force_err)
if(NOT 0 EQUAL force_result)
    message(FATAL_ERROR
        "Force reflection with a missing generated input failed:\n"
        "${force_out}\n${force_err}")
endif()
if(NOT EXISTS "${ROOT}/model.hpp")
    message(FATAL_ERROR "Force reflection did not restore its generated input")
endif()
