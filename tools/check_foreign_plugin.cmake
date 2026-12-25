# Builds the example isolated plugin with another compiler and runs the host test against it
# (ADR 0018). The host is the GCC build of the test executable; the plugin is compiled by `CXX`
# (clang++ by default) with a static libstdc++/libgcc, so nothing is shared between the two but the
# C ABI of the host services table.
#
#   cmake -DSOURCE_DIR=<repo> -DBUILD_DIR=<repo>/build/ci-foreign -DCXX=<clang++>
#         -DHOST_TEST=<isolated_plugin_test executable> -DPYTHON=python -P tools/check_foreign_plugin.cmake

if(NOT SOURCE_DIR OR NOT HOST_TEST OR NOT CXX)
    message(FATAL_ERROR "check_foreign_plugin: SOURCE_DIR, HOST_TEST and CXX are required")
endif()
if(NOT BUILD_DIR)
    set(BUILD_DIR "${SOURCE_DIR}/build/ci-foreign")
endif()
if(NOT PYTHON)
    set(PYTHON python)
endif()
if(NOT OBJDUMP)
    set(OBJDUMP objdump)
endif()

file(MAKE_DIRECTORY "${BUILD_DIR}")
set(_plugin "${BUILD_DIR}/isolated_gauge_foreign.dll")

execute_process(
    COMMAND "${CXX}" -std=c++20 -O1 -shared "-I${SOURCE_DIR}/include"
        "-o" "${_plugin}"
        "${SOURCE_DIR}/examples/plugin_isolated_gauge/plugin.cpp"
        -static-libgcc -static-libstdc++ "-Wl,--no-undefined" "-Wl,--export-all-symbols"
        "-Wl,--enable-runtime-pseudo-reloc"
    RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
if(NOT _code EQUAL 0)
    message(FATAL_ERROR "foreign plugin build failed:\n${_out}")
endif()

execute_process(
    COMMAND "${PYTHON}" "${SOURCE_DIR}/tools/check_isolated.py" "--binary" "${_plugin}"
        "--objdump" "${OBJDUMP}" "--forbid" imgui dist_imgui isolated_plugin_test
    RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
if(NOT _code EQUAL 0)
    message(FATAL_ERROR "foreign plugin depends on the host:\n${_out}")
endif()

execute_process(COMMAND "${HOST_TEST}" "${_plugin}" RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
if(NOT _code EQUAL 0)
    message(FATAL_ERROR "host test failed with the foreign plugin:\n${_out}")
endif()

# The isolated GL3 renderer plugin, same source, another compiler: pixel parity with the in-tree GL3
# renderer built by GCC.
if(GL3_TEST AND EXISTS "${GL3_TEST}")
    set(_gl3 "${BUILD_DIR}/isolated_renderer_gl3_foreign.dll")
    execute_process(
        COMMAND "${CXX}" -std=c++20 -O1 -shared "-I${SOURCE_DIR}/include" "-o" "${_gl3}"
            "${SOURCE_DIR}/examples/plugin_isolated_renderer_gl3/plugin.cpp"
            -static-libgcc -static-libstdc++ "-Wl,--no-undefined" "-Wl,--export-all-symbols"
            "-Wl,--enable-runtime-pseudo-reloc" -lopengl32
        RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
    if(NOT _code EQUAL 0)
        message(FATAL_ERROR "foreign renderer plugin build failed:\n${_out}")
    endif()
    execute_process(
        COMMAND "${PYTHON}" "${SOURCE_DIR}/tools/check_isolated.py" "--binary" "${_gl3}"
            "--objdump" "${OBJDUMP}" "--forbid" imgui dist_imgui isolated_renderer_gl3_test
        RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
    if(NOT _code EQUAL 0)
        message(FATAL_ERROR "foreign renderer plugin depends on the host:\n${_out}")
    endif()
    execute_process(COMMAND "${GL3_TEST}" "${_gl3}" RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
    if(NOT _code EQUAL 0)
        message(FATAL_ERROR "GL3 parity failed with the foreign renderer plugin:\n${_out}")
    endif()
    message(STATUS "foreign renderer plugin: pixel parity ok")
endif()

# The isolated display plugin (window + input + GL3 renderer) compiled by the same foreign compiler.
if(DISPLAY_TEST AND EXISTS "${DISPLAY_TEST}")
    set(_display "${BUILD_DIR}/isolated_display_glfw_gl3_foreign.dll")
    execute_process(
        COMMAND "${CXX}" -std=c++20 -O1 -shared "-I${SOURCE_DIR}/include" "-o" "${_display}"
            "${SOURCE_DIR}/examples/plugin_isolated_display_glfw_gl3/display.cpp"
            "${SOURCE_DIR}/examples/plugin_isolated_renderer_gl3/plugin.cpp"
            -static-libgcc -static-libstdc++ "-Wl,--no-undefined" "-Wl,--export-all-symbols"
            "-Wl,--enable-runtime-pseudo-reloc" -lglfw3 -lopengl32
        RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
    if(NOT _code EQUAL 0)
        message(FATAL_ERROR "foreign display plugin build failed:\n${_out}")
    endif()
    execute_process(
        COMMAND "${PYTHON}" "${SOURCE_DIR}/tools/check_isolated.py" "--binary" "${_display}"
            "--objdump" "${OBJDUMP}" "--forbid" imgui dist_imgui isolated_display_glfw_gl3_test
        RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
    if(NOT _code EQUAL 0)
        message(FATAL_ERROR "foreign display plugin depends on the host:\n${_out}")
    endif()
    execute_process(COMMAND "${DISPLAY_TEST}" "${_display}" RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
    if(NOT _code EQUAL 0)
        message(FATAL_ERROR "display test failed with the foreign display plugin:\n${_out}")
    endif()
    message(STATUS "foreign display plugin: frame protocol ok")
endif()

message(STATUS "foreign plugin: built with ${CXX}, loaded by the GCC host, parity ok")
