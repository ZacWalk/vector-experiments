cmake_minimum_required(VERSION 3.21)

execute_process(COMMAND "${EXE}" --help TIMEOUT 5
  RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT result STREQUAL "0" OR NOT out MATCHES "^Usage: vector-experiments" OR NOT err STREQUAL "")
  message(FATAL_ERROR "--help: expected usage on stdout and exit 0, got ${result}\n${out}${err}")
endif()

function(check_rejected diagnostic)
  execute_process(COMMAND "${EXE}" ${ARGN} TIMEOUT 5
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT result STREQUAL "2" OR NOT out STREQUAL "" OR NOT err MATCHES "${diagnostic}.*Usage: vector-experiments")
    message(FATAL_ERROR "${ARGN}: expected a diagnostic on stderr and exit 2, got ${result}\n${out}${err}")
  endif()
endfunction()

check_rejected("Invalid measurement budget" 12x)
check_rejected("Invalid measurement budget" 10001)
check_rejected("Expected at most one argument" 1 unexpected)
