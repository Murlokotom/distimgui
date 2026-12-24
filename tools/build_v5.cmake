# V5 needs a bootstrap pass: the plugin DLLs import the Dear ImGui symbols from the executable, so
# the executable must be linked first to produce its import library. CMake cannot express that
# ordering inside one configure, so this script does it in two passes.
#
# Usage:
#   cmake -DSOURCE_DIR=<repo> -DPRESET=mingw-debug-v5 -P tools/build_v5.cmake

# One download for every preset: the archives are pinned and verified, so sharing the cache
# between build trees is safe (ADR 0017).
set(ENV{DISTIMGUI_VENDOR_CACHE} "${SOURCE_DIR}/build/_vendor-cache")

if(NOT SOURCE_DIR)
    message(FATAL_ERROR "SOURCE_DIR is required")
endif()
if(NOT PRESET)
    set(PRESET mingw-debug-v5)
endif()
if(NOT EXE_TARGET)
    set(EXE_TARGET dist_imgui_test_host_stb)
endif()
if(NOT PLUGINS_OPTION)
    set(PLUGINS_OPTION DISTIMGUI_V5_PLUGINS)
endif()

set(binary_dir "${SOURCE_DIR}/build/${PRESET}")

message(STATUS "[v5] pass 1: executable only (produces the runtime import library)")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --preset "${PRESET}" "-D${PLUGINS_OPTION}=OFF"
        "-DDISTIMGUI_VENDOR_MODE=download"
    WORKING_DIRECTORY "${SOURCE_DIR}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "[v5] configure (pass 1) failed: ${result}")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${binary_dir}" --target ${EXE_TARGET}
    WORKING_DIRECTORY "${SOURCE_DIR}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "[v5] linking the executable failed: ${result}")
endif()

message(STATUS "[v5] pass 2: plugins and tests")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --preset "${PRESET}" "-D${PLUGINS_OPTION}=ON"
        "-DDISTIMGUI_VENDOR_MODE=download"
    WORKING_DIRECTORY "${SOURCE_DIR}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "[v5] configure (pass 2) failed: ${result}")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${binary_dir}"
    WORKING_DIRECTORY "${SOURCE_DIR}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "[v5] build failed: ${result}")
endif()

execute_process(
    COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${binary_dir}" --output-on-failure
    WORKING_DIRECTORY "${SOURCE_DIR}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "[v5] tests failed: ${result}")
endif()

message(STATUS "[v5] done")
