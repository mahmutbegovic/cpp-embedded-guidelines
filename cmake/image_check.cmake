# Checks a linked image.
#   ELF                  the image
#   NM, SIZE             the target's nm and size tools
#   FORBID_SYMBOLS       ;-list of regexes no defined symbol may match
#   REQUIRE_SYMBOLS      ;-list of regexes some defined symbol must match
#   NONEMPTY_SECTIONS    ;-list of sections that must exist with size > 0
#   ABSENT_SECTIONS      ;-list of sections that must not exist
#   REQUIRE_FILES        ;-list of glob patterns that must match a file
#
#   cmake -DELF=... -DNM=... -DSIZE=... [...] -P image_check.cmake

cmake_minimum_required(VERSION 3.25)

foreach(var ELF NM SIZE)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "image_check: ${var} not set")
    endif()
endforeach()
if(NOT EXISTS "${ELF}")
    message(FATAL_ERROR "image_check: ${ELF} doesn't exist")
endif()

execute_process(COMMAND ${NM} --defined-only ${ELF}
                OUTPUT_VARIABLE symbols RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "image_check: ${NM} failed")
endif()
string(REPLACE "\n" ";" symbol_lines "${symbols}")
set(names)
foreach(line IN LISTS symbol_lines)
    if(line MATCHES "^[0-9a-fA-F]+ [A-Za-z] (.+)$")
        list(APPEND names "${CMAKE_MATCH_1}")
    endif()
endforeach()

foreach(pattern IN LISTS FORBID_SYMBOLS)
    foreach(name IN LISTS names)
        if(name MATCHES "${pattern}")
            message(FATAL_ERROR "${ELF}: forbidden symbol ${name} (${pattern})")
        endif()
    endforeach()
endforeach()

foreach(pattern IN LISTS REQUIRE_SYMBOLS)
    set(found FALSE)
    foreach(name IN LISTS names)
        if(name MATCHES "${pattern}")
            set(found TRUE)
            break()
        endif()
    endforeach()
    if(NOT found)
        message(FATAL_ERROR "${ELF}: no symbol matches ${pattern}")
    endif()
endforeach()

execute_process(COMMAND ${SIZE} -A ${ELF} OUTPUT_VARIABLE sections)
foreach(section IN LISTS NONEMPTY_SECTIONS)
    string(REPLACE "." "\\." escaped "${section}")
    if(NOT sections MATCHES "(^|\n)${escaped} +([0-9]+)" OR CMAKE_MATCH_2 EQUAL 0)
        message(FATAL_ERROR "${ELF}: section ${section} missing or empty:\n${sections}")
    endif()
endforeach()
foreach(section IN LISTS ABSENT_SECTIONS)
    string(REPLACE "." "\\." escaped "${section}")
    if(sections MATCHES "(^|\n)${escaped} ")
        message(FATAL_ERROR "${ELF}: section ${section} present:\n${sections}")
    endif()
endforeach()

foreach(pattern IN LISTS REQUIRE_FILES)
    file(GLOB matches "${pattern}")
    if(NOT matches)
        message(FATAL_ERROR "${ELF}: no file matches ${pattern}")
    endif()
endforeach()

message(STATUS "${ELF}: image checks passed")
