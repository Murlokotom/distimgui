# Verifies that third_party/** is byte-identical to the tree recorded in vendor.lock (ADR 0014).
#
#   cmake -DVENDOR_DIR=<third_party> -DLOCK=<vendor.lock> -P cmake/check_vendor.cmake
#
# Exits non-zero on a modified, missing or unexpected file. Extra files matter as much as changed
# ones: a stray file in a vendored tree is how "just one small patch" starts.

if(NOT VENDOR_DIR)
    message(FATAL_ERROR "check_vendor: VENDOR_DIR is required")
endif()
if(NOT LOCK OR NOT EXISTS "${LOCK}")
    message(FATAL_ERROR "check_vendor: lock file is missing: ${LOCK}")
endif()

file(STRINGS "${LOCK}" _lines)

set(_expected "")
set(_missing "")
set(_changed "")
set(_count 0)

foreach(_line IN LISTS _lines)
    if(_line STREQUAL "" OR _line MATCHES "^#")
        continue()
    endif()
    string(REGEX REPLACE "[ \t]+" ";" _fields "${_line}")
    list(GET _fields 0 _hash)
    string(REGEX REPLACE "^[^ \t]+[ \t]+" "" _path "${_line}")
    string(STRIP "${_path}" _path)
    set(_full "${VENDOR_DIR}/${_path}")
    list(APPEND _expected "${_path}")
    math(EXPR _count "${_count} + 1")

    if(NOT EXISTS "${_full}")
        list(APPEND _missing "${_path}")
    else()
        file(SHA256 "${_full}" _actual)
        if(NOT _actual STREQUAL _hash)
            list(APPEND _changed "${_path}")
        endif()
    endif()
endforeach()

# Every file under the tree must be in the lock as well.
file(GLOB_RECURSE _present RELATIVE "${VENDOR_DIR}" "${VENDOR_DIR}/*")
set(_unexpected "")
foreach(_path IN LISTS _present)
    # Our own provenance notes are not upstream files and are not in the lock.
    get_filename_component(_name "${_path}" NAME)
    if(_name STREQUAL "VENDOR.md" OR _name STREQUAL "vendor.lock")
        continue()
    endif()
    list(FIND _expected "${_path}" _index)
    if(_index EQUAL -1)
        list(APPEND _unexpected "${_path}")
    endif()
endforeach()

if(_missing)
    message(SEND_ERROR "vendor: missing files: ${_missing}")
endif()
if(_changed)
    message(SEND_ERROR "vendor: modified files: ${_changed}")
endif()
if(_unexpected)
    message(SEND_ERROR "vendor: files not in the lock: ${_unexpected}")
endif()
if(_missing OR _changed OR _unexpected)
    message(FATAL_ERROR "vendor: third_party/ differs from vendor.lock; restore it from the pinned tag "
                        "or update the lock deliberately (tools/update_vendor_lock.py)")
endif()

message(STATUS "vendor: ${_count} files match the lock")
