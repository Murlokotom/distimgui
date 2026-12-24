# Compatibility matrix: builds and tests the project against several Dear ImGui tags (ADR 0013).
#
#   cmake -DSOURCE_DIR=<repo> -DBUILD_ROOT=<build>/compat \
#         [-DCMAKE_CXX_COMPILER=<path>] [-DCXX_STANDARD=11] [-DEXCLUDE_GOLDEN=ON] \
#         -P tools/verify_compat.cmake
#
# Every tag in cmake/compat_pins.cmake is downloaded, verified, configured with
# DISTIMGUI_VENDOR_MODE=external and built. The golden test is excluded by default: its baselines
# belong to the pinned tag, and another version legitimately draws a different demo.
#
# The matrix proves the claim "these sources build and pass their structural tests against
# IMGUI_VERSION_NUM <min>..<max>". It cannot prove pixel equality across versions, and does not try.

cmake_minimum_required(VERSION 3.20)

if(NOT SOURCE_DIR)
    message(FATAL_ERROR "verify_compat: SOURCE_DIR is required")
endif()
if(NOT BUILD_ROOT)
    set(BUILD_ROOT "${SOURCE_DIR}/build/compat-matrix")
endif()
if(NOT EXCLUDE_GOLDEN)
    set(EXCLUDE_GOLDEN ON)
endif()
if(NOT CXX_COMPILER)
    set(CXX_COMPILER "${CMAKE_CXX_COMPILER}")
endif()

include("${SOURCE_DIR}/cmake/compat_pins.cmake")

set(_downloads "${BUILD_ROOT}/_download")
file(MAKE_DIRECTORY "${_downloads}")

set(_passed "")
set(_failed "")

foreach(_entry IN LISTS DISTIMGUI_COMPAT_MATRIX)
    string(REPLACE "|" ";" _fields "${_entry}")
    list(GET _fields 0 _tag)
    list(GET _fields 1 _url)
    list(GET _fields 2 _sha)

    message(STATUS "==> ${_tag}")

    set(_zip "${_downloads}/${_tag}.zip")
    set(_ok TRUE)
    if(NOT EXISTS "${_zip}")
        file(DOWNLOAD "${_url}" "${_zip}" EXPECTED_HASH "SHA256=${_sha}" STATUS _status TLS_VERIFY ON)
        list(GET _status 0 _code)
        list(GET _status 1 _message)
        if(NOT _code EQUAL 0)
            message(SEND_ERROR "${_tag}: download failed: ${_message}")
            set(_ok FALSE)
        endif()
    endif()

    if(_ok)
        set(_extract "${_downloads}/${_tag}")
        if(NOT EXISTS "${_extract}/.extracted")
            file(MAKE_DIRECTORY "${_extract}")
            file(ARCHIVE_EXTRACT INPUT "${_zip}" DESTINATION "${_extract}")
            file(WRITE "${_extract}/.extracted" "1\n")
        endif()
        file(GLOB _roots LIST_DIRECTORIES true "${_extract}/*")
        set(_imgui "")
        foreach(_candidate IN LISTS _roots)
            if(IS_DIRECTORY "${_candidate}")
                set(_imgui "${_candidate}")
            endif()
        endforeach()
        if(NOT _imgui)
            message(SEND_ERROR "${_tag}: archive has no root directory")
            set(_ok FALSE)
        endif()
    endif()

    if(_ok)
        set(_build "${BUILD_ROOT}/${_tag}")
        set(_configure -S "${SOURCE_DIR}" -B "${_build}" -G Ninja
            "-DCMAKE_BUILD_TYPE=Debug"
            "-DDISTIMGUI_VENDOR_MODE=external"
            "-DDISTIMGUI_IMGUI_DIR=${_imgui}"
            "-DDISTIMGUI_BUILD_EXAMPLES=OFF")
        if(CXX_COMPILER)
            list(APPEND _configure "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}")
        endif()
        if(CXX_STANDARD)
            list(APPEND _configure "-DDISTIMGUI_CXX_STANDARD=${CXX_STANDARD}")
        endif()

        execute_process(COMMAND ${CMAKE_COMMAND} ${_configure}
            RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
        if(NOT _code EQUAL 0)
            message(SEND_ERROR "${_tag}: configure failed:\n${_out}")
            set(_ok FALSE)
        endif()
    endif()

    if(_ok)
        execute_process(COMMAND ${CMAKE_COMMAND} --build "${_build}"
            RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
        if(NOT _code EQUAL 0)
            message(SEND_ERROR "${_tag}: build failed:\n${_out}")
            set(_ok FALSE)
        endif()
    endif()

    if(_ok)
        set(_exclude "")
        if(EXCLUDE_GOLDEN)
            set(_exclude -E golden)
        endif()
        execute_process(COMMAND ${CMAKE_CTEST_COMMAND} --test-dir "${_build}" ${_exclude} --output-on-failure
            RESULT_VARIABLE _code OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
        if(NOT _code EQUAL 0)
            message(SEND_ERROR "${_tag}: tests failed:\n${_out}")
            set(_ok FALSE)
        endif()
    endif()

    if(_ok)
        message(STATUS "${_tag}: ok")
        list(APPEND _passed "${_tag}")
    else()
        list(APPEND _failed "${_tag}")
    endif()
endforeach()

message(STATUS "compat matrix: passed ${_passed}")
if(_failed)
    message(FATAL_ERROR "compat matrix: failed ${_failed}")
endif()
message(STATUS "compat matrix: all tags passed")
