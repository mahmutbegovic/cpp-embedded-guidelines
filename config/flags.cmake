# Target-independent compile and link settings from guidelines/build.md.
#
# Usage, after project() and with a cross toolchain file in place:
#
#   include(path/to/flags.cmake)
#   add_executable(firmware ...)
#   embedded_cpp_target_options(firmware)
#
# Target-specific flags (-mcpu, the C library variant such as
# --specs=nano.specs, the linker script) stay in your toolchain file or
# project.

include(CheckIPOSupported)
check_ipo_supported(RESULT EMBEDDED_CPP_IPO_SUPPORTED OUTPUT _ipo_error LANGUAGES C CXX)

# The size tool next to the compiler: arm-none-eabi-g++ -> arm-none-eabi-size.
if(NOT CMAKE_SIZE)
    get_filename_component(_compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    get_filename_component(_compiler_name "${CMAKE_CXX_COMPILER}" NAME)
    string(REGEX REPLACE "g\\+\\+.*$" "size" _size_name "${_compiler_name}")
    find_program(CMAKE_SIZE NAMES "${_size_name}" llvm-size size
                 HINTS "${_compiler_dir}")
endif()

function(embedded_cpp_target_options target)
    # BLD-01: C++23, required, no GNU extensions.
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF)

    target_compile_options(${target} PRIVATE
        # BLD-03
        -Wall -Wextra
        # BLD-04
        -ffunction-sections -fdata-sections
        # BLD-02
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>)

    target_link_options(${target} PRIVATE
        # BLD-04. The section flags are repeated at link time because with
        # LTO, code generation happens there.
        -ffunction-sections -fdata-sections -Wl,--gc-sections
        # BLD-06
        -Wl,-Map=$<TARGET_FILE:${target}>.map,--cref)

    # BLD-05: LTO in release builds.
    if(EMBEDDED_CPP_IPO_SUPPORTED)
        set_target_properties(${target} PROPERTIES
            INTERPROCEDURAL_OPTIMIZATION_RELEASE ON
            INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL ON)
    endif()

    # BLD-06: size report after every link.
    if(CMAKE_SIZE)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${target}>
            VERBATIM)
    endif()
endfunction()

# BLD-08
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
