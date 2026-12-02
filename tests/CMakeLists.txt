# Host verification: unit tests, compile-fail tests and a strict-profile build
# of the example code. Test tooling uses exceptions and the heap; the firmware
# restrictions apply to the code under test, not to the tests.

option(CEG_SANITIZE "Build the host tests with AddressSanitizer and UBSan" OFF)

# GoogleTest 1.17.0. SYSTEM: third-party headers, outside the warning profile.
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG 52eb8108c5bdec04579160ae17225d66034bd723 # v1.17.0
    SYSTEM)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)
include(GoogleTest)

# --- Strict profile ----------------------------------------------------------
# The example code and the link-time helpers compiled with the first-party
# firmware flags (BLD-01..03), so a warning in a header fails the build. The
# objects are never linked; this target also gives clang-tidy its compile
# commands (STY-03).
add_library(ceg_strict_profile OBJECT
    strict/instantiate.cpp
    ${PROJECT_SOURCE_DIR}/examples/src/vendor_uart.cpp
    ${PROJECT_SOURCE_DIR}/config/no_heap.cpp
    ${PROJECT_SOURCE_DIR}/config/no_static_destructors.cpp)
embedded_cpp_target_options(ceg_strict_profile)
target_link_libraries(ceg_strict_profile PRIVATE ceg_examples)

# --- Unit tests --------------------------------------------------------------
add_executable(ceg_host_tests
    host/behavior_test.cpp
    host/concurrency_test.cpp
    host/conversion_test.cpp
    host/etl_profile_test.cpp
    host/interop_test.cpp
    host/reg_test.cpp
    support/fake_vendor_uart.cpp
    support/fatal_error.cpp
    ${PROJECT_SOURCE_DIR}/examples/src/vendor_uart.cpp)
set_target_properties(ceg_host_tests PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)
target_compile_options(ceg_host_tests PRIVATE ${EMBEDDED_CPP_BASE_WARNINGS})
target_include_directories(ceg_host_tests PRIVATE support)
target_link_libraries(ceg_host_tests PRIVATE ceg_examples GTest::gtest_main)
if(CEG_SANITIZE)
    set(_ceg_sanitizers -fsanitize=address,undefined -fno-sanitize-recover=all
                        -fno-omit-frame-pointer)
    target_compile_options(ceg_host_tests PRIVATE ${_ceg_sanitizers})
    target_link_options(ceg_host_tests PRIVATE ${_ceg_sanitizers})
endif()
gtest_discover_tests(ceg_host_tests DISCOVERY_MODE PRE_TEST)

# The ETL profile again, as in a release build.
add_executable(ceg_etl_profile_ndebug host/etl_profile_test.cpp)
set_target_properties(ceg_etl_profile_ndebug PROPERTIES
    CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_definitions(ceg_etl_profile_ndebug PRIVATE NDEBUG)
target_compile_options(ceg_etl_profile_ndebug PRIVATE ${EMBEDDED_CPP_BASE_WARNINGS})
target_link_libraries(ceg_etl_profile_ndebug PRIVATE ceg_examples GTest::gtest_main)
gtest_discover_tests(ceg_etl_profile_ndebug DISCOVERY_MODE PRE_TEST TEST_PREFIX ndebug.)

# --- Compile-fail tests ------------------------------------------------------
# Each source compiles as is (the control case) and must fail to compile with
# -DCEG_CASE=<n>, with a diagnostic matching the given regex.
separate_arguments(_ceg_cxx_flags NATIVE_COMMAND "${CMAKE_CXX_FLAGS}")
set(CEG_COMPILE_CHECK_FLAGS
    ${_ceg_cxx_flags}
    -std=c++23 -fno-exceptions -fno-rtti
    ${EMBEDDED_CPP_BASE_WARNINGS} -Werror=unused-result
    -I${PROJECT_SOURCE_DIR}/examples/include
    -I${PROJECT_SOURCE_DIR}/config
    -isystem ${etl_SOURCE_DIR}/include)

# The first-party warning profile as errors (BLD-03), for warnings.cpp.
set(CEG_STRICT_CHECK_FLAGS ${EMBEDDED_CPP_STRICT_WARNINGS})
list(TRANSFORM CEG_STRICT_CHECK_FLAGS REPLACE "^\\$<\\$<COMPILE_LANGUAGE:CXX>:(.*)>$" "\\1")
set(CEG_STRICT_CHECK_FLAGS ${CEG_COMPILE_CHECK_FLAGS} ${CEG_STRICT_CHECK_FLAGS} -Werror)

function(ceg_compile_fail source)
    cmake_parse_arguments(ARG "STRICT" "" "" ${ARGN})
    set(_flags ${CEG_COMPILE_CHECK_FLAGS})
    if(ARG_STRICT)
        set(_flags ${CEG_STRICT_CHECK_FLAGS})
    endif()
    get_filename_component(_name ${source} NAME_WE)
    add_test(NAME compile_fail.${_name}.control
        COMMAND ${CMAKE_COMMAND}
            -DCOMPILER=${CMAKE_CXX_COMPILER}
            "-DFLAGS=${_flags}"
            -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/${source}
            -DMODE=pass
            -P ${PROJECT_SOURCE_DIR}/cmake/compile_check.cmake)
    set(_case 0)
    foreach(_expect IN LISTS ARG_UNPARSED_ARGUMENTS)
        math(EXPR _case "${_case} + 1")
        add_test(NAME compile_fail.${_name}.${_case}
            COMMAND ${CMAKE_COMMAND}
                -DCOMPILER=${CMAKE_CXX_COMPILER}
                "-DFLAGS=${_flags}"
                -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/${source}
                -DDEFINE=CEG_CASE=${_case}
                -DMODE=fail
                "-DEXPECT=${_expect}"
                -P ${PROJECT_SOURCE_DIR}/cmake/compile_check.cmake)
    endforeach()
endfunction()

# Diagnostics that GCC and Clang both produce, as alternatives.
set(_no_conversion "conversion from|no viable conversion|cannot convert|could not convert")
set(_unsatisfied "constraints not satisfied|no matching (member )?function|no viable|invalid operands|no match for")
set(_not_constant "non-'?constexpr'? function|not a constant expression|call to consteval function")

ceg_compile_fail(units.cpp
    "${_no_conversion}"
    "${_no_conversion}"
    "${_unsatisfied}"
    "${_not_constant}")
ceg_compile_fail(ble.cpp
    "private|${_no_conversion}|no matching constructor"
    "${_no_conversion}"
    "static assertion failed|static_assert")
ceg_compile_fail(mac.cpp
    "${_not_constant}"
    "${_not_constant}"
    "${_not_constant}")
ceg_compile_fail(reg.cpp
    "${_unsatisfied}"
    "${_unsatisfied}"
    "${_unsatisfied}"
    "value doesn't fit the field"
    "${_unsatisfied}"
    "${_unsatisfied}"
    "${_unsatisfied}"
    "field doesn't fit the register"
    "register layout masks must not overlap"
    "${_unsatisfied}")
ceg_compile_fail(nodiscard.cpp
    "unused-result|nodiscard")
ceg_compile_fail(warnings.cpp STRICT
    "-Werror=conversion|-Wconversion|-Wimplicit-int-conversion|-Wshorten"
    "-Werror=sign-conversion|-Wsign-conversion"
    "-Werror=vla|-Wvla"
    "-Werror=switch-enum|-Wswitch-enum"
    "-Werror=shadow|-Wshadow"
    "-Werror=double-promotion|-Wdouble-promotion"
    "-Werror=return-type|-Wreturn-type")

# --- clang-tidy configuration ------------------------------------------------
# Each fixture breaks one rule; the configured check must report it as an
# error (STY-03). Without clang-tidy the tests are left out, unless
# CEG_REQUIRE_CLANG_TIDY is set (as in the host-clang preset and CI).
option(CEG_REQUIRE_CLANG_TIDY "Fail configuration if clang-tidy is missing" OFF)
find_program(CEG_CLANG_TIDY NAMES clang-tidy-19 clang-tidy)
if(NOT CEG_CLANG_TIDY AND CEG_REQUIRE_CLANG_TIDY)
    message(FATAL_ERROR "clang-tidy not found")
endif()
if(CEG_CLANG_TIDY)
    # Unknown check names or options are errors.
    add_test(NAME tidy.verify_config
        COMMAND ${CEG_CLANG_TIDY} --verify-config
                --config-file=${PROJECT_SOURCE_DIR}/config/.clang-tidy)
    set_tests_properties(tidy.verify_config PROPERTIES
        PASS_REGULAR_EXPRESSION "^No config errors detected")
    foreach(_fixture IN ITEMS
            "no_malloc.cpp=cppcoreguidelines-no-malloc"
            "macro_usage.cpp=cppcoreguidelines-macro-usage"
            "member_init.cpp=cppcoreguidelines-pro-type-member-init"
            "special_members.cpp=cppcoreguidelines-special-member-functions"
            "narrowing.cpp=bugprone-narrowing-conversions"
            "unused_result.cpp=bugprone-unused-return-value"
            "naming.cpp=readability-identifier-naming"
            "missing_override.cpp=modernize-use-override")
        string(REPLACE "=" ";" _parts "${_fixture}")
        list(GET _parts 0 _source)
        list(GET _parts 1 _check)
        add_test(NAME tidy.${_check}
            COMMAND ${CMAKE_COMMAND}
                -DCLANG_TIDY=${CEG_CLANG_TIDY}
                -DCONFIG=${PROJECT_SOURCE_DIR}/config/.clang-tidy
                -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tidy/violations/${_source}
                -DCHECK=${_check}
                "-DEXTRA_ARGS=${_ceg_cxx_flags}"
                -P ${PROJECT_SOURCE_DIR}/cmake/tidy_check.cmake)
    endforeach()
endif()
