# Runs clang-tidy with CONFIG on SOURCE and requires a diagnostic from CHECK,
# so the configuration is known to enforce the rule the check is mapped to.
#
#   cmake -DCLANG_TIDY=... -DCONFIG=... -DSOURCE=... -DCHECK=...
#         [-DEXTRA_ARGS=<compiler flags>] -P tidy_check.cmake

cmake_minimum_required(VERSION 3.25)

foreach(var CLANG_TIDY CONFIG SOURCE CHECK)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "tidy_check: ${var} not set")
    endif()
endforeach()

execute_process(
    COMMAND ${CLANG_TIDY} --config-file=${CONFIG} ${SOURCE} -- -std=c++23 ${EXTRA_ARGS}
    RESULT_VARIABLE rc
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err)

string(REPLACE "." "\\." check_regex "${CHECK}")
if(NOT out MATCHES "error: [^\n]*\\[${check_regex}[],]")
    message(FATAL_ERROR "${SOURCE}: no error from ${CHECK}:\n${out}\n${err}")
endif()
if(rc EQUAL 0)
    message(FATAL_ERROR "${SOURCE}: clang-tidy reported ${CHECK} but exited 0")
endif()
message(STATUS "${SOURCE}: ${CHECK} reported as an error")
