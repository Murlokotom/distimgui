# Builds and tests the module template against a freshly installed package (ADR 0017).
#
#   cmake -DSOURCE_DIR=<repo> [-DBUILD_DIR=<repo>/build/template-check] -P tools/check_template.cmake
#
# Steps: install the static composition into a temporary prefix, configure the template against that
# prefix only, build it and run its smoke test. This is also the installation path a user follows.

if(NOT SOURCE_DIR)
    message(FATAL_ERROR "check_template: SOURCE_DIR is required")
endif()
if(NOT BUILD_DIR)
    set(BUILD_DIR "${SOURCE_DIR}/build/template-check")
endif()
set(_dist "${BUILD_DIR}/distimgui")
set(_prefix "${BUILD_DIR}/prefix")
set(_template "${BUILD_DIR}/template")

file(REMOVE_RECURSE "${BUILD_DIR}")

function(run_step label)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
    if(NOT _code EQUAL 0)
        message(FATAL_ERROR "${label} failed:\n${_out}")
    endif()
endfunction()

message(STATUS "==> template: configure distimgui")
run_step("configure" ${CMAKE_COMMAND} -S "${SOURCE_DIR}" -B "${_dist}" -G Ninja
    "-DCMAKE_BUILD_TYPE=Release"
    "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}"
    "-DDISTIMGUI_BUILD_EXAMPLES=OFF"
    "-DDISTIMGUI_BUILD_TESTS=OFF"
    "-DDISTIMGUI_ENABLE_INSTALL=ON")

message(STATUS "==> template: build distimgui")
run_step("build" ${CMAKE_COMMAND} --build "${_dist}")

message(STATUS "==> template: install")
run_step("install" ${CMAKE_COMMAND} --install "${_dist}" --prefix "${_prefix}")

message(STATUS "==> template: configure against the package")
run_step("template configure" ${CMAKE_COMMAND} -S "${SOURCE_DIR}/template" -B "${_template}" -G Ninja
    "-DCMAKE_BUILD_TYPE=Release"
    "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}"
    "-DDistImgui_DIR=${_prefix}/lib/cmake/DistImgui")

message(STATUS "==> template: build")
run_step("template build" ${CMAKE_COMMAND} --build "${_template}")

message(STATUS "==> template: test")
run_step("template test" ${CMAKE_CTEST_COMMAND} --test-dir "${_template}" --output-on-failure)

message(STATUS "template: ok")
