# Verifies that the shipped binaries do not mix C runtimes.
#
# Why it matters: modules exchange objects across boundaries (ImDrawList, ImFont, ImGuiContext).
# Two CRTs mean two heaps, and freeing memory across them corrupts the process in ways that are
# nearly impossible to debug. See doc/02-abi-contract.md section 5 and agents/build.md section 2.
#
# Usage:
#   cmake "-DOBJDUMP=objdump" "-DBINARY_DIR=<build dir>" -P cmake/check_shared_crt.cmake
#
# Every *.exe/*.dll under the build directory is inspected (CMake's own helper binaries are skipped).
# The check is deliberately pragmatic rather than absolute:
#   * importing libstdc++ without libgcc is normal: libgcc is pulled in only when its own symbols
#     (unwinding, 128-bit helpers) are referenced, while libstdc++-6.dll depends on it itself;
#   * a binary that does not import libstdc++ but references C++ runtime symbols (__cxa_*, _ZSt*,
#     operator new/delete) was linked with a static libstdc++ - the failure this test exists for;
#   * a C++ binary that genuinely uses no C++ runtime is accepted: it cannot allocate through the
#     C++ heap at all, so it cannot violate the rule.

if(NOT BINARY_DIR)
    message(FATAL_ERROR "BINARY_DIR is required")
endif()
if(NOT OBJDUMP)
    set(OBJDUMP objdump)
endif()

set(binaries "")
if(WIN32)
    file(GLOB_RECURSE candidates "${BINARY_DIR}/*.exe" "${BINARY_DIR}/*.dll")
else()
    file(GLOB_RECURSE candidates "${BINARY_DIR}/*.so*" "${BINARY_DIR}/*.dylib")
endif()

# Isolated plugins (ADR 0018) link their own C++ runtime on purpose and exchange no objects with the
# host; the caller passes their full paths in EXEMPT, separated by '|'.
set(exempt_paths "")
if(EXEMPT)
    string(REPLACE "|" ";" exempt_paths "${EXEMPT}")
    foreach(exempt IN LISTS exempt_paths)
        if(exempt)
            file(TO_CMAKE_PATH "${exempt}" exempt_candidate)
            string(TOLOWER "${exempt_candidate}" exempt_candidate)
            list(APPEND exempt_paths "${exempt_candidate}")
        endif()
    endforeach()
endif()

foreach(candidate IN LISTS candidates)
    # CMake's own compiler-id test binaries live under CMakeFiles/ and are not ours.
    if(candidate MATCHES "/CMakeFiles/")
        continue()
    endif()
    file(TO_CMAKE_PATH "${candidate}" normalized)
    string(TOLOWER "${normalized}" normalized)
    list(FIND exempt_paths "${normalized}" exempt_index)
    if(NOT exempt_index EQUAL -1)
        message(STATUS "  exempt   ${candidate} (isolated plugin, own C++ runtime)")
        continue()
    endif()
    list(APPEND binaries "${candidate}")
endforeach()

list(LENGTH binaries count)
if(count EQUAL 0)
    message(FATAL_ERROR "no binaries found under ${BINARY_DIR}")
endif()

set(failures "")
set(checked 0)

foreach(binary IN LISTS binaries)
    execute_process(COMMAND "${OBJDUMP}" -p "${binary}" OUTPUT_VARIABLE imports RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        set(failures "${failures}objdump -p failed: ${binary}\n")
        continue()
    endif()
    string(REPLACE "\r\n" "\n" imports "${imports}")

    set(has_libstdcpp FALSE)
    set(has_libgcc FALSE)
    if(imports MATCHES "DLL Name: *libstdc\\+\\+-6\\.dll")
        set(has_libstdcpp TRUE)
    endif()
    if(imports MATCHES "DLL Name: *libgcc_s_(seh|dw2)-1\\.dll")
        set(has_libgcc TRUE)
    endif()

    get_filename_component(name "${binary}" NAME)

    if(has_libstdcpp)
        message(STATUS "  ok       ${name} (shared libstdc++)")
        math(EXPR checked "${checked} + 1")
        continue()
    endif()

    execute_process(COMMAND "${OBJDUMP}" -t "${binary}" OUTPUT_VARIABLE symbols RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        set(failures "${failures}objdump -t failed: ${binary}\n")
        continue()
    endif()
    string(REPLACE "\r\n" "\n" symbols "${symbols}")

    if(symbols MATCHES "__cxa_|_ZSt|_Znwm|_ZdlPv")
        message(STATUS "  STATIC   ${name} (C++ runtime symbols, no shared libstdc++)")
        set(failures "${failures}static libstdc++: ${binary}\n")
    else()
        message(STATUS "  ok       ${name} (no C++ runtime usage)")
        math(EXPR checked "${checked} + 1")
    endif()
endforeach()

if(failures)
    message(STATUS "")
    message(STATUS "shared CRT check failed:")
    message(STATUS "${failures}")
    message(FATAL_ERROR "static or mixed CRT detected (doc/02-abi-contract.md section 5)")
endif()

message(STATUS "shared CRT: ${checked} binaries ok")
