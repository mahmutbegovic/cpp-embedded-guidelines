# Firmware link and image checks, built with the cross toolchain.
#
#   ceg_firmware           a compliant program that uses the examples, linked
#                          as shipped: guard, gc-sections, LTO in release
#   heap_*                 programs that allocate; each must fail to link
#                          (MEM-03), checked by link_check.cmake
#   ok_*                   programs that must link under the same guard
#   check_*                images whose symbols and sections are checked
#
# Fixture sources are compiled as part of the default build, so a compile
# error fails the build instead of passing a link test.

set(CEG_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/firmware.ld)
set(CEG_CMAKE_DIR ${PROJECT_SOURCE_DIR}/cmake)
set(CEG_FORBIDDEN_UNDEFINED ceg_heap_allocation_is_forbidden)

# Startup code, shared by every image.
add_library(ceg_startup OBJECT startup.cpp call_main.c)
embedded_cpp_target_options(ceg_startup)

# Stand-in vendor driver: vendor warning profile (BLD-03).
add_library(ceg_vendor_stub STATIC vendor_stub.c)
embedded_cpp_target_options(ceg_vendor_stub VENDOR)
target_include_directories(ceg_vendor_stub PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/examples/include)

# Links an image from OBJECT_LIBRARY plus the startup code, under the heap
# guard and the firmware link options.
#   STATIC_DESTRUCTORS  add config/no_static_destructors.cpp
#   EXCLUDE             leave the image out of the default build
function(ceg_firmware_image name object_library)
    cmake_parse_arguments(ARG "STATIC_DESTRUCTORS;EXCLUDE" "" "LIBRARIES" ${ARGN})
    if(ARG_EXCLUDE)
        add_executable(${name} EXCLUDE_FROM_ALL)
    else()
        add_executable(${name})
    endif()
    target_sources(${name} PRIVATE
        $<TARGET_OBJECTS:${object_library}>
        $<TARGET_OBJECTS:ceg_startup>)
    if(ARG_STATIC_DESTRUCTORS)
        target_sources(${name} PRIVATE
            ${PROJECT_SOURCE_DIR}/config/no_static_destructors.cpp)
    endif()
    target_link_libraries(${name} PRIVATE ${ARG_LIBRARIES})
    embedded_cpp_target_options(${name})
    embedded_cpp_firmware_options(${name})
    embedded_cpp_no_heap(${name})
    target_link_options(${name} PRIVATE -T${CEG_LINKER_SCRIPT})
    set_target_properties(${name} PROPERTIES LINK_DEPENDS ${CEG_LINKER_SCRIPT})
endfunction()

function(ceg_fixture_objects name)
    add_library(${name}_obj OBJECT ${ARGN})
    embedded_cpp_target_options(${name}_obj)
    target_link_libraries(${name}_obj PRIVATE ceg_examples)
endfunction()

function(ceg_image_check name image)
    add_test(NAME ${name}
        COMMAND ${CMAKE_COMMAND}
            -DELF=$<TARGET_FILE:${image}>
            -DNM=${CMAKE_NM}
            -DSIZE=${CMAKE_SIZE}
            ${ARGN}
            -P ${CEG_CMAKE_DIR}/image_check.cmake)
endfunction()

# --- The compliant program ---------------------------------------------------

ceg_fixture_objects(ceg_firmware main.cpp ${PROJECT_SOURCE_DIR}/examples/src/vendor_uart.cpp)
target_link_libraries(ceg_firmware_obj PRIVATE ceg_vendor_stub)
ceg_firmware_image(ceg_firmware ceg_firmware_obj STATIC_DESTRUCTORS
    LIBRARIES ceg_vendor_stub)
target_link_options(ceg_firmware PRIVATE LINKER:--wrap=abort)

set(CEG_ALLOCATOR_SYMBOLS
    "^(__wrap_)?_?(malloc|calloc|realloc|reallocf|aligned_alloc|memalign|valloc|pvalloc|free)(_r)?$"
    "^_Zn[wa]j" # operator new, new[] (32-bit size_t)
    "^__cxa_throw$")

if(CMAKE_BUILD_TYPE MATCHES "^(Release|MinSizeRel)$")
    # CON-07: with LTO the reports come from the link step.
    set(CEG_STACK_USAGE_FILES "${CMAKE_CURRENT_BINARY_DIR}/ceg_firmware*.ltrans*.su")
else()
    set(CEG_STACK_USAGE_FILES
        "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/ceg_firmware_obj.dir/main.cpp.su")
endif()

ceg_image_check(firmware_image ceg_firmware
    "-DFORBID_SYMBOLS=${CEG_ALLOCATOR_SYMBOLS}"
    "-DREQUIRE_SYMBOLS=^Reset_Handler$;^TIMER0_IRQHandler$"
    "-DNONEMPTY_SECTIONS=.isr_vector;.text"
    "-DREQUIRE_FILES=$<TARGET_FILE:ceg_firmware>.map;${CEG_STACK_USAGE_FILES}")

# --- Programs that must link -------------------------------------------------

ceg_fixture_objects(ok_placement heap/placement.cpp)
ceg_firmware_image(ok_placement ok_placement_obj)

ceg_fixture_objects(ok_static_destructor heap/static_destructor.cpp)
ceg_firmware_image(ok_static_destructor ok_static_destructor_obj STATIC_DESTRUCTORS)

foreach(image ok_placement ok_static_destructor)
    ceg_image_check(${image}_image ${image}
        "-DFORBID_SYMBOLS=${CEG_ALLOCATOR_SYMBOLS}")
endforeach()

# --- Programs that must not link (MEM-03) ------------------------------------

function(ceg_heap_fixture name)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBRARIES;ALLOW_UNDEFINED" ${ARGN})
    ceg_fixture_objects(${name} ${ARG_SOURCES})
    ceg_firmware_image(${name} ${name}_obj EXCLUDE LIBRARIES ${ARG_LIBRARIES})
    add_test(NAME ${name}
        COMMAND ${CMAKE_COMMAND}
            -DBUILD_DIR=${CMAKE_BINARY_DIR}
            -DTARGET=${name}
            -DEXPECT_UNDEFINED=${CEG_FORBIDDEN_UNDEFINED}
            "-DALLOW_UNDEFINED=${ARG_ALLOW_UNDEFINED}"
            -P ${CEG_CMAKE_DIR}/link_check.cmake)
    # Link tests drive the build tool; don't run them alongside each other.
    set_tests_properties(${name} PROPERTIES RESOURCE_LOCK cmake_build)
endfunction()

ceg_heap_fixture(heap_new_scalar SOURCES heap/new_scalar.cpp)
ceg_heap_fixture(heap_new_array SOURCES heap/new_array.cpp)
ceg_heap_fixture(heap_new_aligned SOURCES heap/new_aligned.cpp)
ceg_heap_fixture(heap_new_nothrow SOURCES heap/new_nothrow.cpp)
ceg_heap_fixture(heap_c_malloc SOURCES heap/c_malloc.c)
ceg_heap_fixture(heap_c_calloc SOURCES heap/c_calloc.c)
ceg_heap_fixture(heap_c_realloc SOURCES heap/c_realloc.c)
ceg_heap_fixture(heap_c_aligned_alloc SOURCES heap/c_aligned_alloc.c)
ceg_heap_fixture(heap_stdio_printf SOURCES heap/stdio_printf.cpp)
# Without no_static_destructors.cpp.
ceg_heap_fixture(heap_static_destructor SOURCES heap/static_destructor.cpp)

# MEM-04: libstdc++'s memory_resource.o constructs new_delete_resource in its
# static initializer, which references aligned operator new. Any use of
# std::pmr::memory_resource links that object, even with a null upstream.
ceg_heap_fixture(heap_pmr_null_upstream SOURCES heap/pmr_null_upstream.cpp)

add_library(ceg_heap_library STATIC heap/heap_library.cpp)
embedded_cpp_target_options(ceg_heap_library)
ceg_heap_fixture(heap_library_alloc SOURCES heap/library_alloc.cpp
    LIBRARIES ceg_heap_library)

# --- Toolchain behavior the guidelines rely on -------------------------------

# BLD-05: KEEP() retains a section; [[gnu::used]] alone does not.
ceg_fixture_objects(check_retention checks/retention.cpp)
ceg_firmware_image(check_retention check_retention_obj)
ceg_image_check(check_retention_image check_retention
    "-DNONEMPTY_SECTIONS=.ceg_kept"
    "-DABSENT_SECTIONS=.ceg_used_only")

# ERR-05, ERR-08: .at() out of range with -fno-exceptions and libstdc++_nano
# calls abort(), not __cxa_throw. newlib's abort() raises SIGABRT, and the
# signal code allocates, so without a replacement the guard rejects it.
ceg_heap_fixture(heap_at_default_abort SOURCES checks/at_out_of_range.cpp)

ceg_fixture_objects(check_at checks/at_out_of_range.cpp checks/at_abort.cpp)
ceg_firmware_image(check_at check_at_obj)
target_link_options(check_at PRIVATE LINKER:--wrap=abort)
ceg_image_check(check_at_image check_at
    "-DREQUIRE_SYMBOLS=^__wrap_abort$;^_ZSt24__throw_out_of_range_fmtPKcz$"
    "-DFORBID_SYMBOLS=^__cxa_throw$;^_?raise(_r)?$;^abort$")
