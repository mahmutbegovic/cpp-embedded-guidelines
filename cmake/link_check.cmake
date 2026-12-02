# Builds TARGET in BUILD_DIR, which must fail at link time with an undefined
# reference to every symbol in EXPECT_UNDEFINED, and to no symbol outside
# EXPECT_UNDEFINED and ALLOW_UNDEFINED (both ;-lists). The target's sources
# are compiled as part of the default build, so a compile error can't be
# mistaken for the expected link failure.
#
#   cmake -DBUILD_DIR=... -DTARGET=... -DEXPECT_UNDEFINED=...
#         [-DALLOW_UNDEFINED=...] -P link_check.cmake

cmake_minimum_required(VERSION 3.25)

foreach(var BUILD_DIR TARGET EXPECT_UNDEFINED)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "link_check: ${var} not set")
    endif()
endforeach()

execute_process(
    # LC_ALL=C: the linker's messages unlocalized, as parsed below.
    COMMAND ${CMAKE_COMMAND} -E env LC_ALL=C
            ${CMAKE_COMMAND} --build ${BUILD_DIR} --target ${TARGET}
    RESULT_VARIABLE rc
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err)
set(log "${out}\n${err}")

if(rc EQUAL 0)
    message(FATAL_ERROR "${TARGET}: linked, but must not")
endif()
if(log MATCHES "error: [^\n]*\\.(c|cpp):" OR log MATCHES "\\.(c|cpp):[0-9]+:[0-9]+: error")
    message(FATAL_ERROR "${TARGET}: failed to compile, not to link:\n${log}")
endif()

string(REGEX MATCHALL "undefined reference to `[^']+'" refs "${log}")
list(TRANSFORM refs REPLACE "undefined reference to `([^']+)'" "\\1")
list(REMOVE_DUPLICATES refs)
if(NOT refs)
    message(FATAL_ERROR "${TARGET}: failed without an undefined reference:\n${log}")
endif()
foreach(expected IN LISTS EXPECT_UNDEFINED)
    if(NOT expected IN_LIST refs)
        message(FATAL_ERROR
            "${TARGET}: no undefined reference to ${expected}:\n${log}")
    endif()
endforeach()
foreach(ref IN LISTS refs)
    if(NOT ref IN_LIST EXPECT_UNDEFINED AND NOT ref IN_LIST ALLOW_UNDEFINED)
        message(FATAL_ERROR
            "${TARGET}: unexpected undefined reference to ${ref}:\n${log}")
    endif()
endforeach()
message(STATUS "${TARGET}: link failed as expected (${refs})")
