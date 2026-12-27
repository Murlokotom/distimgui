# Copies missing Windows runtime DLLs next to installed executables.
#
# The install prefix is self-contained: after `cmake --install` the bin directory holds the project
# binaries plus their non-system DLL dependencies (MinGW C/C++ runtime, GLFW, FreeType and its
# transitive libraries). `file(GET_RUNTIME_DEPENDENCIES)` resolves the dependency graph from the
# installed binaries; the helper runs as an install script after all install(TARGETS) rules.
#
# Included both from project CMakeLists (to register the install rule) and from the generated
# install script (to run the copy).

if(POLICY CMP0207)
    cmake_policy(SET CMP0207 NEW)
endif()

if(NOT COMMAND distimgui_copy_missing_runtime_dlls)
    function(distimgui_copy_missing_runtime_dlls bin_dir search_dirs_pipe)
        if(NOT WIN32)
            return()
        endif()
        if(NOT IS_DIRECTORY "${bin_dir}")
            return()
        endif()
        string(REPLACE "|" ";" search_dirs "${search_dirs_pipe}")
        list(APPEND search_dirs "${bin_dir}")
        list(REMOVE_DUPLICATES search_dirs)

        set(_iteration 0)
        set(_changed TRUE)
        while(_changed AND _iteration LESS 8)
            set(_changed FALSE)
            file(GLOB _exes "${bin_dir}/*.exe")
            file(GLOB _libs "${bin_dir}/*.dll")
            if(NOT _exes AND NOT _libs)
                break()
            endif()
            set(_exe_args "")
            set(_lib_args "")
            if(_exes)
                set(_exe_args EXECUTABLES ${_exes})
            endif()
            if(_libs)
                set(_lib_args LIBRARIES ${_libs})
            endif()
            file(GET_RUNTIME_DEPENDENCIES
                RESOLVED_DEPENDENCIES_VAR _resolved
                UNRESOLVED_DEPENDENCIES_VAR _unresolved
                ${_exe_args}
                ${_lib_args}
                DIRECTORIES ${search_dirs}
                PRE_EXCLUDE_REGEXES "api-ms-win-.*" "ext-ms-.*"
                POST_EXCLUDE_REGEXES ".*[\\\\/][Ww][Ii][Nn][Dd][Oo][Ww][Ss][\\\\/].*")
            foreach(_dependency IN LISTS _resolved)
                get_filename_component(_name "${_dependency}" NAME)
                if(NOT EXISTS "${bin_dir}/${_name}")
                    file(INSTALL DESTINATION "${bin_dir}" TYPE FILE FILES "${_dependency}")
                    message(STATUS "distimgui: copied runtime dependency ${_name}")
                    set(_changed TRUE)
                endif()
            endforeach()
            math(EXPR _iteration "${_iteration}+1")
        endwhile()
    endfunction()
endif()

function(distimgui_install_runtime_dependencies destination)
    if(NOT WIN32)
        return()
    endif()
    set(_search_dirs "")
    foreach(_compiler IN ITEMS "${CMAKE_CXX_COMPILER}" "${CMAKE_C_COMPILER}")
        if(_compiler)
            get_filename_component(_compiler_dir "${_compiler}" DIRECTORY)
            if(IS_DIRECTORY "${_compiler_dir}")
                list(APPEND _search_dirs "${_compiler_dir}")
            endif()
        endif()
    endforeach()
    foreach(_extra_dir IN LISTS ARGN)
        if(_extra_dir AND IS_DIRECTORY "${_extra_dir}")
            list(APPEND _search_dirs "${_extra_dir}")
        endif()
    endforeach()
    if(DEFINED DistImgui_PREFIX AND IS_DIRECTORY "${DistImgui_PREFIX}/bin")
        list(APPEND _search_dirs "${DistImgui_PREFIX}/bin")
    endif()
    list(REMOVE_DUPLICATES _search_dirs)
    string(REPLACE ";" "|" _search_pipe "${_search_dirs}")
    install(CODE "
        include(\"${CMAKE_CURRENT_FUNCTION_LIST_FILE}\")
        distimgui_copy_missing_runtime_dlls(\"\${CMAKE_INSTALL_PREFIX}/${destination}\" \"${_search_pipe}\")
    ")
endfunction()
