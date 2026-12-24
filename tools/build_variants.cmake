# Builds the demo application for every composition variant and installs each one into
# exec/<variant>/ so it can be launched by hand.
#
# Usage:
#   cmake -DSOURCE_DIR=<repo> -DCURRENT_BINARY_DIR=<dir> -P tools/build_variants.cmake
#
# The tree that invoked the script is not rebuilt (that would deadlock the outer build); it is only
# installed, because it has just been built.

# One download for every preset: the archives are pinned and verified, so sharing the cache
# between build trees is safe (ADR 0017).
set(ENV{DISTIMGUI_VENDOR_CACHE} "${SOURCE_DIR}/build/_vendor-cache")

if(NOT SOURCE_DIR)
    message(FATAL_ERROR "SOURCE_DIR is required")
endif()

# Parallel lists: variant name <-> configure preset. (Quoted "a;b" strings would be flattened into
# one list by CMake, so the pairs are kept separate.)
set(variant_names v3-static v1-monolithic-dll v2-dynamic-facade v4-modules-dll)
set(variant_presets mingw-debug mingw-debug-v1 mingw-debug-v2 mingw-debug-v4)

set(failed 0)
foreach(index RANGE 0 3)
    list(GET variant_names ${index} variant_name)
    list(GET variant_presets ${index} preset)
    set(binary_dir "${SOURCE_DIR}/build/${preset}")

    if(EXISTS "${CURRENT_BINARY_DIR}" AND "${binary_dir}" STREQUAL "${CURRENT_BINARY_DIR}")
        message(STATUS "[${variant_name}] already built by the outer build; installing only")
    else()
        message(STATUS "[${variant_name}] configuring ${preset}")
        execute_process(
            COMMAND "${CMAKE_COMMAND}" --preset "${preset}"
            WORKING_DIRECTORY "${SOURCE_DIR}"
            RESULT_VARIABLE result)
        if(NOT result EQUAL 0)
            message(WARNING "[${variant_name}] configure failed (${result})")
            math(EXPR failed "${failed} + 1")
            continue()
        endif()

        message(STATUS "[${variant_name}] building")
        execute_process(
            COMMAND "${CMAKE_COMMAND}" --build --preset "${preset}"
            WORKING_DIRECTORY "${SOURCE_DIR}"
            RESULT_VARIABLE result)
        if(NOT result EQUAL 0)
            message(WARNING "[${variant_name}] build failed (${result})")
            math(EXPR failed "${failed} + 1")
            continue()
        endif()
    endif()

    message(STATUS "[${variant_name}] installing into exec/${variant_name}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --install "${binary_dir}" --prefix "${SOURCE_DIR}"
        WORKING_DIRECTORY "${SOURCE_DIR}"
        RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(WARNING "[${variant_name}] install failed (${result})")
        math(EXPR failed "${failed} + 1")
    endif()
endforeach()

if(failed GREATER 0)
    message(FATAL_ERROR "${failed} variant(s) failed; see the log above")
endif()

message(STATUS "all demo variants installed under ${SOURCE_DIR}/exec")
