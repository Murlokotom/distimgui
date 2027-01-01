cmake_minimum_required(VERSION 3.20)
project(distimgui_template LANGUAGES C CXX)

# Minimal plugin project built against distimgui fetched with FetchContent.
#
# The same small widget is compiled in three modes:
#   TEMPLATE_STATIC - static archive linked into the application, direct Dear ImGui calls;
#   TEMPLATE_SHARED - DLL + import library linked to the shared runtime, direct Dear ImGui calls;
#   TEMPLATE_IPLUGIN - isolated DLL over the C ABI, host services 5..7 and UI tunnel v6.
#
# The application builds once per enabled mode (template_app_static/shared/iplugin). After
# `cmake --install` every needed file (executables, plugin/runtime DLLs and the MinGW/GLFW/FreeType
# runtime DLLs) is in <repo>/exec/<Debug|Release>/bin.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(TEMPLATE_STATIC "Build the template plugin as a static archive" ON)
option(TEMPLATE_SHARED "Build the template plugin as a shared library" ON)
option(TEMPLATE_IPLUGIN "Build the template plugin as an isolated plugin DLL" ON)
option(TEMPLATE_BUILD_APPS "Build the template applications" ON)

if(NOT TEMPLATE_STATIC AND NOT TEMPLATE_SHARED AND NOT TEMPLATE_IPLUGIN)
    message(FATAL_ERROR "distimgui template: enable at least one of TEMPLATE_STATIC, TEMPLATE_SHARED, TEMPLATE_IPLUGIN")
endif()

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    if(CMAKE_BUILD_TYPE)
        set(_template_install_type "${CMAKE_BUILD_TYPE}")
    else()
        set(_template_install_type "Debug")
    endif()
    get_filename_component(_template_repo_root "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
    set(CMAKE_INSTALL_PREFIX "${_template_repo_root}/exec/${_template_install_type}" CACHE PATH "Install prefix" FORCE)
endif()
set(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT FALSE)

include(FetchContent)
if(NOT TARGET DistImgui::runtime)
    # distimgui itself is an external project: FetchContent downloads it and adds it in-tree.
    set(SINGLE_SHARED ON CACHE BOOL "" FORCE)
    set(SINGLE_STATIC OFF CACHE BOOL "" FORCE)
    set(SEPARATED_SHARED OFF CACHE BOOL "" FORCE)
    set(EXAMPLE OFF CACHE BOOL "" FORCE)
    set(DISTIMGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(DISTIMGUI_ENABLE_INSTALL ON CACHE BOOL "" FORCE)
    set(DISTIMGUI_GIT_REPOSITORY "https://github.com/Murlokotom/distimgui.git" CACHE STRING "distimgui repository URL")
    set(DISTIMGUI_GIT_TAG "main" CACHE STRING "distimgui git revision")
    if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_DISTIMGUI AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../include/dist/distimgui_module.h")
        # Inside a distimgui checkout: use the enclosing source tree as the FetchContent source.
        set(FETCHCONTENT_SOURCE_DIR_DISTIMGUI "${CMAKE_CURRENT_SOURCE_DIR}/..")
    endif()
    FetchContent_Declare(DistImgui
        GIT_REPOSITORY "${DISTIMGUI_GIT_REPOSITORY}"
        GIT_TAG "${DISTIMGUI_GIT_TAG}")
    FetchContent_MakeAvailable(DistImgui)
    set(_distimgui_root "${distimgui_SOURCE_DIR}")
    include("${_distimgui_root}/cmake/DistImguiRuntimeDeps.cmake")
endif()
if(NOT _distimgui_root)
    message(FATAL_ERROR "distimgui template: cannot locate the fetched distimgui source directory")
endif()

add_subdirectory(src)
if(TEMPLATE_BUILD_APPS)
    add_subdirectory(app)
endif()
distimgui_install_runtime_dependencies(bin)
