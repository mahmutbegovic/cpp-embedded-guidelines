# Compiles SOURCE with COMPILER and FLAGS (a ;-list), optionally with
# -D<DEFINE>. MODE=pass: must compile. MODE=fail: must fail, and the
# diagnostics must match the CMake regex EXPECT.
#
#   cmake -DCOMPILER=... -DFLAGS=... -DSOURCE=... [-DDEFINE=...]
#         -DMODE=pass|fail [-DEXPECT=...] -P compile_check.cmake

cmake_minimum_required(VERSION 3.25)

foreach(var COMPILER SOURCE MODE)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "compile_check: ${var} not set")
    endif()
endforeach()

set(define_arg)
if(DEFINE)
    set(define_arg "-D${DEFINE}")
endif()

execute_process(
    # Full compilation, not -fsyntax-only: GCC reports some warnings
    # (-Wreturn-type among them) only after parsing.
    # LC_ALL=C: ASCII quotes in diagnostics, whatever the runner's locale.
    COMMAND ${CMAKE_COMMAND} -E env LC_ALL=C
            ${COMPILER} ${FLAGS} ${define_arg} -c -o /dev/null ${SOURCE}
    RESULT_VARIABLE rc
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err)

if(MODE STREQUAL "pass")
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "control case failed to compile:\n${err}")
    endif()
    message(STATUS "control case compiled")
elseif(MODE STREQUAL "fail")
    if(rc EQUAL 0)
        message(FATAL_ERROR "${DEFINE}: compiled, but must not")
    endif()
    if(NOT err MATCHES "${EXPECT}")
        message(FATAL_ERROR
            "${DEFINE}: failed, but not with the expected diagnostic "
            "(regex: ${EXPECT}):\n${err}")
    endif()
    string(REGEX MATCH "[^\n]*error[^\n]*" first_error "${err}")
    message(STATUS "${DEFINE}: failed as expected: ${first_error}")
else()
    message(FATAL_ERROR "compile_check: MODE must be pass or fail")
endif()
