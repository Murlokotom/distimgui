# Generates a .def EXPORTS file from a static library, so an executable can export exactly the
# symbols its plugins need. MinGW's --export-all-symbols on an executable is not enough: symbols
# that the executable itself never references are not exported.
#
# Usage: cmake -DNM=<nm> -DINPUT=<lib.a> -DOUTPUT=<file.def> -P tools/gen_def.cmake

if(NOT NM OR NOT INPUT OR NOT OUTPUT)
    message(FATAL_ERROR "NM, INPUT and OUTPUT are required")
endif()

execute_process(
    COMMAND "${NM}" -g --defined-only "${INPUT}"
    OUTPUT_VARIABLE symbols
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "nm failed on ${INPUT}: ${result}")
endif()

string(REPLACE "\r\n" "\n" symbols "${symbols}")
string(REPLACE "\n" ";" lines "${symbols}")

set(names "")
foreach(line IN LISTS lines)
    if(line STREQUAL "")
        continue()
    endif()
    string(REGEX MATCH "[^ \t]+$" name "${line}")
    if(name STREQUAL "")
        continue()
    endif()
    list(APPEND names "${name}")
endforeach()

list(REMOVE_DUPLICATES names)
list(LENGTH names count)

set(content "EXPORTS\n")
foreach(name IN LISTS names)
    string(APPEND content "    ${name}\n")
endforeach()

file(WRITE "${OUTPUT}" "${content}")
message(STATUS "distimgui: wrote ${count} exported symbols to ${OUTPUT}")
