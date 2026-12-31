cmake_minimum_required(VERSION 3.20)
project(usertest LANGUAGES C CXX)

# Hard example: distimgui (SEPARATED_SHARED + backend plugins) and four isolated widget plugins
# driven by a sandboxed Lua script. External projects are looked up as installed CMake packages
# first; when not installed they are fetched from GitHub (pinned overrides are possible through the
# standard FetchContent variables):
#   DistImgui                - runtime, fonts, backends, host services and plugin loader
#   DistImGuiLua             - the Lua plugin (IPLUGIN)
#   DistImGuiColorTextEdit   - text editor widget plugin (IPLUGIN)
#   DistVisualNodeSystem     - node graph widget plugin (IPLUGIN)
#   DistImGuiRichMd          - rich Markdown widget plugin (IPLUGIN)
#
# The default install prefix is <repo>/exec/<Debug|Release>; after `cmake --install` the bin
# directory contains the executable, the Lua script, every runtime/plugin DLL and the missing
# MinGW/GLFW/FreeType runtime DLLs, so the example runs without modifying PATH.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    if(CMAKE_BUILD_TYPE)
        set(_usertest_install_type "${CMAKE_BUILD_TYPE}")
    else()
        set(_usertest_install_type "Debug")
    endif()
    get_filename_component(_usertest_repo_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    set(CMAKE_INSTALL_PREFIX "${_usertest_repo_root}/exec/${_usertest_install_type}" CACHE PATH "Install prefix" FORCE)
endif()
set(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT FALSE)

if(NOT DEFINED CACHE_DIR)
    set(CACHE_DIR "${CMAKE_BINARY_DIR}/_vendor" CACHE PATH "Download cache for third-party source archives")
endif()

# Options used when a dependency is fetched from GitHub (harmless when installed packages are used).
set(DISTIMGUILUA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISTIMGUILUA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DISTIMGUICT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISTIMGUICT_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DISTVNS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISTVNS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DISTRICHMD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISTRICHMD_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(STATIC OFF CACHE BOOL "" FORCE)
set(SHARED OFF CACHE BOOL "" FORCE)
set(IPLUGIN ON CACHE BOOL "" FORCE)

include(FetchContent)

set(DISTIMGUI_GIT_REPOSITORY "https://github.com/Murlokotom/distimgui.git" CACHE STRING "distimgui repository URL")
set(DISTIMGUI_GIT_TAG "main" CACHE STRING "distimgui git revision")
find_package(DistImgui CONFIG QUIET)
if(NOT TARGET DistImgui::runtime)
    # Fixed distimgui configuration for the fetched source: separated shared runtime and two
    # backend DLLs (OpenGL3/GLFW + DX11/Win32).
    set(SINGLE_SHARED OFF CACHE BOOL "" FORCE)
    set(SINGLE_STATIC OFF CACHE BOOL "" FORCE)
    set(SEPARATED_SHARED ON CACHE BOOL "" FORCE)
    set(BACKEND "OPENGL3_GLFW;DX11_WIN32" CACHE STRING "" FORCE)
    set(BACKEND_PLUGIN ON CACHE BOOL "" FORCE)
    set(FONT_PLUGIN OFF CACHE BOOL "" FORCE)
    set(IPLUGIN_SUPPORT ON CACHE BOOL "" FORCE)
    set(EXAMPLE OFF CACHE BOOL "" FORCE)
    set(DISTIMGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(DISTIMGUI_ENABLE_INSTALL ON CACHE BOOL "" FORCE)
    if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_DISTIMGUI AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../include/dist/distimgui_module.h")
        # Inside a distimgui checkout: use the enclosing source tree as the FetchContent source.
        set(FETCHCONTENT_SOURCE_DIR_DISTIMGUI "${CMAKE_CURRENT_SOURCE_DIR}/../..")
    endif()
    FetchContent_Declare(DistImgui
        GIT_REPOSITORY "${DISTIMGUI_GIT_REPOSITORY}"
        GIT_TAG "${DISTIMGUI_GIT_TAG}")
    FetchContent_MakeAvailable(DistImgui)
    set(_distimgui_root "${distimgui_SOURCE_DIR}")
    if(NOT _distimgui_root)
        message(FATAL_ERROR "usertest: cannot locate the fetched distimgui source directory")
    endif()

    set(DISTIMGUI_IN_TREE TRUE)
    set(DISTIMGUI_INCLUDE_DIR "${_distimgui_root}/include")
    set(DISTIMGUI_INCLUDE_DIR "${DISTIMGUI_INCLUDE_DIR}")
    set(DISTIMGUILUA_IMGUI_INCLUDE_DIR "${DISTIMGUI_IMGUI_DIR}" CACHE PATH "" FORCE)
    set(DISTIMGUICT_IMGUI_INCLUDE_DIR "${DISTIMGUI_IMGUI_DIR}" CACHE PATH "" FORCE)
    set(DistImgui_INCLUDE_DIR "${DISTIMGUI_INCLUDE_DIR}")
    set(DistImgui_PACKING "SEPARATED_SHARED")
    set(DistImgui_IPLUGIN_SUPPORT ON)
    set(DistImgui_BACKEND_PLUGIN ON)
    set(DistImgui_FONT_PLUGIN OFF)
    set(DistImgui_INCLUDE_IMPLOT ON)
    set(DistImgui_INCLUDE_IMPLOT3D ON)
    set(DistImgui_CXX_STANDARD 20)
    set(DistImgui_CXX_COMPILER_ID "${CMAKE_CXX_COMPILER_ID}")
    set(DistImgui_CXX_COMPILER_VERSION "${CMAKE_CXX_COMPILER_VERSION}")
    set(DistImgui_BACKENDS "OPENGL3_GLFW;DX11_WIN32")
    set(DistImgui_PREFIX "${CMAKE_INSTALL_PREFIX}")
else()
    set(_distimgui_root "${DistImgui_PREFIX}")
    set(DISTIMGUI_IN_TREE TRUE)
    set(DISTIMGUI_INCLUDE_DIR "${DistImgui_INCLUDE_DIR}")
    set(DISTIMGUI_IMGUI_DIR "${DISTIMGUI_INCLUDE_DIR}/third_party/imgui")
    set(DISTIMGUILUA_IMGUI_INCLUDE_DIR "${DISTIMGUI_IMGUI_DIR}" CACHE PATH "" FORCE)
    set(DISTIMGUICT_IMGUI_INCLUDE_DIR "${DISTIMGUI_IMGUI_DIR}" CACHE PATH "" FORCE)
endif()

function(_usertest_resolve_external package git_var tag_var repo_url tag default_target include_var source_var out_target out_include)
    find_package(${package} CONFIG QUIET)
    set(_target "")
    set(_include "")
    if(TARGET ${package}::plugin_iplugin)
        set(_target ${package}::plugin_iplugin)
        set(_include "${${package}_INCLUDE_DIR}")
    endif()
    if(_target STREQUAL "")
        set(${git_var} "${repo_url}" CACHE STRING "${package} repository URL")
        set(${tag_var} "${tag}" CACHE STRING "${package} git revision")
        FetchContent_Declare(${package} GIT_REPOSITORY "${${git_var}}" GIT_TAG "${${tag_var}}")
        FetchContent_MakeAvailable(${package})
        if(NOT TARGET ${default_target})
            message(FATAL_ERROR "usertest: ${package} did not define ${default_target}")
        endif()
        set(_target ${default_target})
        set(_include "${${source_var}}/include")
    endif()
    set(${out_target} "${_target}" PARENT_SCOPE)
    set(${out_include} "${_include}" PARENT_SCOPE)
endfunction()

_usertest_resolve_external(DistImGuiLua DISTIMGUILUA_GIT_REPOSITORY DISTIMGUILUA_GIT_TAG
    "https://github.com/Murlokotom/DistImGuiLua.git" "main" distimgui_lua_iplugin
    DISTIMGUILUA_INCLUDE_DIR distimguilua_SOURCE_DIR DISTIMGUILUA_PLUGIN_TARGET DISTIMGUILUA_INCLUDE_DIR)
_usertest_resolve_external(DistImGuiColorTextEdit DISTIMGUICT_GIT_REPOSITORY DISTIMGUICT_GIT_TAG
    "https://github.com/Murlokotom/DistImGuiColorTextEdit.git" "main" distimgui_colortextedit_iplugin
    DISTIMGUICT_INCLUDE_DIR DistImGuiColorTextEdit_SOURCE_DIR DISTIMGUICT_PLUGIN_TARGET DISTIMGUICT_INCLUDE_DIR)
_usertest_resolve_external(DistVisualNodeSystem DISTVNS_GIT_REPOSITORY DISTVNS_GIT_TAG
    "https://github.com/Murlokotom/DistVisualNodeSystem.git" "main" distimgui_visualnodesystem_iplugin
    DISTVNS_INCLUDE_DIR DistVisualNodeSystem_SOURCE_DIR DISTVNS_PLUGIN_TARGET DISTVNS_INCLUDE_DIR)
_usertest_resolve_external(DistImGuiRichMd DISTRICHMD_GIT_REPOSITORY DISTRICHMD_GIT_TAG
    "https://github.com/Murlokotom/DistImGuiRichMd.git" "main" distimgui_richmd_iplugin
    DISTRICHMD_INCLUDE_DIR DistImGuiRichMd_SOURCE_DIR DISTRICHMD_PLUGIN_TARGET DISTRICHMD_INCLUDE_DIR)

add_executable(usertest main.cpp)
target_compile_definitions(usertest PRIVATE DISTIMGUILUA_IPLUGIN=1)
target_include_directories(usertest PRIVATE "${DISTIMGUILUA_INCLUDE_DIR}")
target_compile_options(usertest PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(usertest PRIVATE
    DistImgui::runtime
    DistImgui::imgui_fonts_stb
    DistImgui::imgui_fonts_freetype
    DistImgui::dist_imgui_loader
    DistImgui::dist_imgui_host_services
    DistImgui::dist_imgui_widget_tunnel
    DistImgui::dist_imgui_abi)
foreach(_backend IN LISTS DistImgui_BACKENDS)
    string(TOLOWER "${_backend}" _lower)
    if(TARGET DistImgui::imgui_display_${_lower})
        target_link_libraries(usertest PRIVATE DistImgui::imgui_display_${_lower})
    elseif(TARGET DistImgui::backend_${_lower})
        target_link_libraries(usertest PRIVATE DistImgui::backend_${_lower})
    endif()
endforeach()
add_dependencies(usertest
    ${DISTIMGUILUA_PLUGIN_TARGET}
    ${DISTIMGUICT_PLUGIN_TARGET}
    ${DISTVNS_PLUGIN_TARGET}
    ${DISTRICHMD_PLUGIN_TARGET})

function(_usertest_copy_if_shared target dependency)
    if(NOT TARGET ${dependency})
        return()
    endif()
    get_target_property(_dep_type ${dependency} TYPE)
    if(_dep_type STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${dependency}>" "$<TARGET_FILE_DIR:${target}>"
            VERBATIM)
    endif()
endfunction()
foreach(_dep IN ITEMS
        DistImgui::runtime
        DistImgui::imgui_fonts_stb
        DistImgui::imgui_fonts_freetype
        DistImgui::implot
        DistImgui::implot3d
        ${DISTIMGUILUA_PLUGIN_TARGET}
        ${DISTIMGUICT_PLUGIN_TARGET}
        ${DISTVNS_PLUGIN_TARGET}
        ${DISTRICHMD_PLUGIN_TARGET})
    _usertest_copy_if_shared(usertest ${_dep})
endforeach()
foreach(_backend IN LISTS DistImgui_BACKENDS)
    string(TOLOWER "${_backend}" _lower)
    if(TARGET DistImgui::backend_${_lower})
        _usertest_copy_if_shared(usertest DistImgui::backend_${_lower})
    elseif(TARGET DistImgui::imgui_display_${_lower})
        _usertest_copy_if_shared(usertest DistImgui::imgui_display_${_lower})
    endif()
endforeach()
add_custom_command(TARGET usertest POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/usertest.lua" "$<TARGET_FILE_DIR:usertest>"
    VERBATIM)

if(UNIX)
    set_target_properties(usertest PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
endif()
install(TARGETS usertest RUNTIME DESTINATION bin)
install(FILES usertest.lua DESTINATION bin)
if(_distimgui_root AND EXISTS "${_distimgui_root}/cmake/DistImguiRuntimeDeps.cmake")
    include("${_distimgui_root}/cmake/DistImguiRuntimeDeps.cmake")
    distimgui_install_runtime_dependencies(bin)
endif()
