if(NOT DEFINED BUILD_DIR OR NOT DEFINED TRANSLATION_TARGET OR NOT DEFINED TRANSLATION_SOURCE OR NOT DEFINED TRANSLATION_CATALOG)
    message(FATAL_ERROR "BUILD_DIR, TRANSLATION_TARGET, TRANSLATION_SOURCE, and TRANSLATION_CATALOG are required")
endif()

if(NOT EXISTS "${TRANSLATION_CATALOG}")
    message(FATAL_ERROR "Expected generated translation catalog is missing: ${TRANSLATION_CATALOG}")
endif()

file(TIMESTAMP "${TRANSLATION_CATALOG}" timestamp_before "%s" UTC)
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E sleep 2
    COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E touch "${TRANSLATION_SOURCE}"
    COMMAND_ERROR_IS_FATAL ANY
)

set(build_command "${CMAKE_COMMAND}" --build "${BUILD_DIR}" --target "${TRANSLATION_TARGET}")
if(DEFINED BUILD_CONFIG AND NOT BUILD_CONFIG STREQUAL "")
    list(APPEND build_command --config "${BUILD_CONFIG}")
endif()

execute_process(
    COMMAND ${build_command}
    RESULT_VARIABLE build_result
    OUTPUT_VARIABLE build_output
    ERROR_VARIABLE build_error
)
if(NOT build_result EQUAL 0)
    message(FATAL_ERROR "Incremental translation build failed:\n${build_output}\n${build_error}")
endif()

file(TIMESTAMP "${TRANSLATION_CATALOG}" timestamp_after "%s" UTC)
if(timestamp_after LESS_EQUAL timestamp_before)
    message(FATAL_ERROR
        "The generated translation catalog was not regenerated after its TS source changed. "
        "Before=${timestamp_before}, after=${timestamp_after}")
endif()

message(STATUS "Verified incremental translation catalog regeneration: ${TRANSLATION_CATALOG}")
