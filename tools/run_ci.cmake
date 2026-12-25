# Local CI for distributed_imgui.
#
# Runs every composition, compares the variants against each other, checks the installed package and
# verifies that a fresh clone builds. Nothing external is required: no CI service, no network.
#
# Usage:
#   cmake -DSOURCE_DIR=<repo> [-DSKIP_CLONE=ON] [-DSKIP_PACKAGE=ON] -P tools/run_ci.cmake
#
# Exit code: 0 only when every step passed.

# One download for every preset: the archives are pinned and verified, so sharing the cache
# between build trees is safe (ADR 0017).
set(ENV{DISTIMGUI_VENDOR_CACHE} "${SOURCE_DIR}/build/_vendor-cache")

if(NOT SOURCE_DIR)
    message(FATAL_ERROR "SOURCE_DIR is required")
endif()
if(NOT CXX_COMPILER)
    set(CXX_COMPILER "C:/msys64/ucrt64/bin/g++.exe")
endif()

# The publication gate runs first: a leaked credential must stop the run before anything else.
find_program(DISTIMGUI_PYTHON NAMES python3 python)
if(NOT DISTIMGUI_PYTHON)
    message(FATAL_ERROR "run_ci: python is required for the secrets scan")
endif()
execute_process(
    COMMAND "${DISTIMGUI_PYTHON}" "${SOURCE_DIR}/tools/scan_secrets.py" "--root" "${SOURCE_DIR}"
    RESULT_VARIABLE scan_result)
if(NOT scan_result EQUAL 0)
    message(FATAL_ERROR "run_ci: the secrets scan found something (agents/secrets.md)")
endif()
execute_process(
    COMMAND "${DISTIMGUI_PYTHON}" "${SOURCE_DIR}/tools/check_links.py" "--root" "${SOURCE_DIR}"
    RESULT_VARIABLE link_result)
if(NOT link_result EQUAL 0)
    message(FATAL_ERROR "run_ci: documentation has broken links (agents/docs.md)")
endif()

set(FAILURES "")
set(STEP_COUNT 0)
set(PARITY_REFERENCE "")
set(PARITY_REFERENCE_NAME "")

# Runs a command and records the step. Extra arguments after `command` are passed through.
function(run_step name)
    set(command ${ARGN})
    string(REPLACE ";" " " printable "${command}")
    message(STATUS "==> ${name}")
    execute_process(
        COMMAND ${command}
        WORKING_DIRECTORY "${SOURCE_DIR}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error_output)
    if(NOT result EQUAL 0)
        message(STATUS "    FAILED (${result})")
        # Ninja and some tools write their diagnostics to stdout, so show both.
        set(_report "${output}\n${error_output}")
        string(LENGTH "${_report}" _report_length)
        if(_report_length GREATER 1500)
            math(EXPR _start "${_report_length} - 1500")
            string(SUBSTRING "${_report}" ${_start} -1 _report)
        endif()
        if(_report)
            message(STATUS "    ${_report}")
        endif()
        # A function's PARENT_SCOPE stops at the next function up, and run_step is called from
        # run_preset, so the failure would be lost. A global property survives every scope.
        set_property(GLOBAL APPEND PROPERTY DISTIMGUI_CI_FAILURES "${name}")
    else()
        message(STATUS "    ok")
    endif()
endfunction()

# Standard one-pass composition: configure, build, test.
function(run_preset name preset)
    run_step("${name}: configure" "${CMAKE_COMMAND}" --preset "${preset}"
        "-DDISTIMGUI_VENDOR_MODE=download")
    run_step("${name}: build" "${CMAKE_COMMAND}" --build "${SOURCE_DIR}/build/${preset}")
    run_step("${name}: test" "${CMAKE_CTEST_COMMAND}" --test-dir "${SOURCE_DIR}/build/${preset}" --output-on-failure)
endfunction()

# Two-pass composition (the plugins need the executable's import library first).
function(run_two_pass name preset exe_target plugins_option)
    run_step("${name}: build" "${CMAKE_COMMAND}"
        "-DSOURCE_DIR=${SOURCE_DIR}"
        "-DPRESET=${preset}"
        "-DEXE_TARGET=${exe_target}"
        "-DPLUGINS_OPTION=${plugins_option}"
        -P "${SOURCE_DIR}/tools/build_v5.cmake")
endfunction()

# ---------------------------------------------------------------------------------------------
message(STATUS "distributed_imgui CI: ${SOURCE_DIR}")

run_preset("V3 static" mingw-debug)
run_preset("V1 monolithic DLL" mingw-debug-v1)
run_preset("V2 dynamic facade" mingw-debug-v2)
run_preset("V4 module DLLs" mingw-debug-v4)
run_preset("V7 minimal profile" mingw-debug-v7)

run_two_pass("V5 static runtime + plugins" mingw-debug-v5
    dist_imgui_test_host_stb DISTIMGUI_V5_PLUGINS)
run_two_pass("V6 hot swap" mingw-debug-v6
    dist_imgui_switch_demo DISTIMGUI_V6_PLUGINS)
run_two_pass("static + external plugins" mingw-debug-ext
    dist_imgui_ext_plugin_test DISTIMGUI_EXT_PLUGINS_DLLS)

# ---------------------------------------------------------------------------------------------
# Cross-variant parity: every composition must produce the same frame hashes as V3.
# V6 and V7 have no golden host by construction (renderer-only plugins and no demo module).
foreach(entry IN ITEMS
        "v3:build/mingw-debug/tests/host/dist_imgui_test_host_stb.exe"
        "v1:build/mingw-debug-v1/tests/host/dist_imgui_test_host_stb.exe"
        "v2:build/mingw-debug-v2/tests/host/dist_imgui_test_host_stb.exe"
        "v4:build/mingw-debug-v4/tests/host/dist_imgui_test_host_stb.exe"
        "v5:build/mingw-debug-v5/v5/bin/dist_imgui_test_host_stb.exe")
    string(REPLACE ":" ";" parts "${entry}")
    list(GET parts 0 variant)
    list(GET parts 1 relative)
    set(host "${SOURCE_DIR}/${relative}")
    if(NOT EXISTS "${host}")
        set(FAILURES "${FAILURES}parity ${variant}: host missing\n")
        continue()
    endif()

    execute_process(
        COMMAND "${host}" --frames 60
        WORKING_DIRECTORY "${SOURCE_DIR}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE frames
        ERROR_VARIABLE error_output)
    if(NOT result EQUAL 0)
        set(FAILURES "${FAILURES}parity ${variant}: host failed (${result})\n")
        continue()
    endif()

    string(REGEX REPLACE "#[^\n]*\n" "" frames "${frames}")
    if(PARITY_REFERENCE_NAME STREQUAL "")
        set(PARITY_REFERENCE "${frames}")
        set(PARITY_REFERENCE_NAME "${variant}")
        message(STATUS "==> parity reference: ${variant}")
    else()
        if(frames STREQUAL PARITY_REFERENCE)
            message(STATUS "==> parity ${variant} == ${PARITY_REFERENCE_NAME}: ok")
        else()
            message(STATUS "==> parity ${variant} != ${PARITY_REFERENCE_NAME}: MISMATCH")
            set(FAILURES "${FAILURES}parity ${variant} differs from ${PARITY_REFERENCE_NAME}\n")
        endif()
    endif()
endforeach()

# ---------------------------------------------------------------------------------------------
if(NOT SKIP_PACKAGE)
    set(prefix "${SOURCE_DIR}/build/ci-install")
    file(REMOVE_RECURSE "${prefix}")
    run_step("package: install" "${CMAKE_COMMAND}" --install "${SOURCE_DIR}/build/mingw-debug" --prefix "${prefix}")
    run_step("package: configure consumer" "${CMAKE_COMMAND}"
        -S "${SOURCE_DIR}/tests/package_consumer"
        -B "${SOURCE_DIR}/build/ci-consumer"
        -G Ninja
        -DCMAKE_BUILD_TYPE=Debug
        "-DCMAKE_PREFIX_PATH=${prefix}"
        -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe)
    run_step("package: build consumer" "${CMAKE_COMMAND}" --build "${SOURCE_DIR}/build/ci-consumer")
    run_step("package: run consumer" "${SOURCE_DIR}/build/ci-consumer/consumer.exe")
endif()

# ---------------------------------------------------------------------------------------------
# The isolated plugin is also built by a second compiler (clang) and loaded by the GCC host: the
# proof that the C ABI boundary is all the two share (ADR 0018).
find_program(DISTIMGUI_CLANG NAMES clang++ clang++.exe HINTS "C:/msys64/ucrt64/bin")
if(DISTIMGUI_CLANG)
    execute_process(
        COMMAND "${CMAKE_COMMAND}"
            "-DSOURCE_DIR=${SOURCE_DIR}"
            "-DBUILD_DIR=${SOURCE_DIR}/build/ci-foreign"
            "-DCXX=${DISTIMGUI_CLANG}"
            "-DHOST_TEST=${SOURCE_DIR}/build/mingw-debug/tests/isolated_plugin/isolated_plugin_test.exe"
            "-DGL3_TEST=${SOURCE_DIR}/build/mingw-debug/tests/isolated_renderer_gl3/isolated_renderer_gl3_test.exe"
            "-DDISPLAY_TEST=${SOURCE_DIR}/build/mingw-debug/tests/isolated_display_glfw_gl3/isolated_display_glfw_gl3_test.exe"
            "-DPYTHON=${DISTIMGUI_PYTHON}"
            -P "${SOURCE_DIR}/tools/check_foreign_plugin.cmake"
        RESULT_VARIABLE result)
    if(result EQUAL 0)
        message(STATUS "==> foreign compiler plugin: ok")
    else()
        message(STATUS "==> foreign compiler plugin: FAILED (${result})")
        set_property(GLOBAL APPEND PROPERTY DISTIMGUI_CI_FAILURES "foreign plugin")
    endif()
else()
    message(STATUS "==> foreign compiler plugin: skipped (no clang++)")
endif()

# ---------------------------------------------------------------------------------------------
# The template is a separate project: it is installed a package, then built against that prefix only.
if(NOT SKIP_TEMPLATE)
    execute_process(
        COMMAND "${CMAKE_COMMAND}"
            "-DSOURCE_DIR=${SOURCE_DIR}"
            "-DBUILD_DIR=${SOURCE_DIR}/build/ci-template"
            "-DCXX_COMPILER=${CXX_COMPILER}"
            -P "${SOURCE_DIR}/tools/check_template.cmake"
        RESULT_VARIABLE result)
    if(result EQUAL 0)
        message(STATUS "==> template: ok")
    else()
        message(STATUS "==> template: FAILED (${result})")
        set(FAILURES "${FAILURES}template: build or smoke test failed (${result})\n")
    endif()
endif()

# ---------------------------------------------------------------------------------------------
if(NOT SKIP_CLONE)
    set(clone "${SOURCE_DIR}/build/ci-clone")
    file(REMOVE_RECURSE "${clone}")
    run_step("clone: clone" "${CMAKE_COMMAND}" -E env "GIT_TERMINAL_PROMPT=0"
        git clone --quiet "${SOURCE_DIR}" "${clone}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --preset mingw-debug
        WORKING_DIRECTORY "${clone}" RESULT_VARIABLE result)
    if(result EQUAL 0)
        execute_process(COMMAND "${CMAKE_COMMAND}" --build "${clone}/build/mingw-debug"
            WORKING_DIRECTORY "${clone}" RESULT_VARIABLE result)
    endif()
    if(result EQUAL 0)
        execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${clone}/build/mingw-debug"
            WORKING_DIRECTORY "${clone}" RESULT_VARIABLE result)
    endif()
    if(result EQUAL 0)
        message(STATUS "==> clone: build + test ok")
    else()
        message(STATUS "==> clone: FAILED (${result})")
        set_property(GLOBAL APPEND PROPERTY DISTIMGUI_CI_FAILURES "clone")
    endif()
endif()

# ---------------------------------------------------------------------------------------------
get_property(FAILURES GLOBAL PROPERTY DISTIMGUI_CI_FAILURES)
if(NOT FAILURES)
    message(STATUS "")
    message(STATUS "CI PASSED")
else()
    message(STATUS "")
    message(STATUS "CI FAILED:")
    message(STATUS "${FAILURES}")
    message(FATAL_ERROR "CI failed")
endif()
