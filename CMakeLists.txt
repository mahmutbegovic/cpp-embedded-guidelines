cmake_minimum_required(VERSION 3.25)
project(cpp_embedded_guidelines LANGUAGES C CXX)

# Verification for the guidelines: host unit tests, compile-fail tests and
# strict-profile builds on the host; firmware link tests with the cross
# toolchain (cmake/arm-none-eabi.cmake). See CMakePresets.json.

include(config/flags.cmake)
include(FetchContent)

embedded_cpp_require_library_features()

# ETL 20.49.0. SYSTEM: its headers are third-party code, outside the strict
# first-party warning profile.
FetchContent_Declare(
    etl
    GIT_REPOSITORY https://github.com/ETLCPP/etl.git
    GIT_TAG 7d604f2e4f7fa79ff49bf675c089656943f9171b # 20.49.0
    SYSTEM)
FetchContent_MakeAvailable(etl)

# The example code, header-only apart from vendor_uart.cpp.
add_library(ceg_examples INTERFACE)
target_include_directories(ceg_examples INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples/include
    ${CMAKE_CURRENT_SOURCE_DIR}/config) # etl_profile.h
target_link_libraries(ceg_examples INTERFACE etl::etl)

enable_testing()

if(CMAKE_CROSSCOMPILING)
    add_subdirectory(examples/firmware)
else()
    add_subdirectory(tests)
endif()
