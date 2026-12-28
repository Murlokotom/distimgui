cmake_minimum_required(VERSION 3.20)
project(usertest LANGUAGES C CXX)

# Hard example: distimgui (SEPARATED_SHARED + backend plugins) and four isolated widget plugins
# driven by a sandboxed Lua script. Every external project is obtained with FetchContent:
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
if(NOT DEFINED DISTIMGUI_LIBCLANG)
    set(DISTIMGUI_LIBCLANG "C:/msys64/ucrt64/bin" CACHE PATH "libclang directory for gen_tunnel.py")
endif()

# Fixed distimgui configuration: separated shared runtime + OpenGL3/GLFW + DX11/Win32 backend DLLs.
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

# All fetched plugins are built in IPLUGIN mode only.
set(STATIC OFF CACHE BOOL "" FORCE)
set(SHARED OFF CACHE BOOL "" FORCE)
set(IPLUGIN ON CACHE BOOL "" FORCE)
set(DISTIMGUILUA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISTIMGUILUA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DISTIMGUICT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISTIMGUICT_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DISTVNS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISTVNS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DISTRICHMD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISTRICHMD_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

include(FetchContent)

set(DISTIMGUI_GIT_REPOSITORY "https://github.com/Murlokotom/distimgui.git" CACHE STRING "distimgui repository URL")
set(DISTIMGUI_GIT_TAG "main" CACHE STRING "distimgui git revision")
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
include("${_distimgui_root}/cmake/DistImguiRuntimeDeps.cmake")

# In-tree metadata expected by the plugin repositories.
set(DISTIMGUI_IN_TREE TRUE)
set(DISTIMGUI_INCLUDE_DIR "${_distimgui_root}/include")
set(DistImgui_INCLUDE_DIR "${DISTIMGUI_INCLUDE_DIR}")
set(DISTIMGUILUA_IMGUI_INCLUDE_DIR "${DISTIMGUI_IMGUI_DIR}" CACHE PATH "" FORCE)
set(DISTIMGUICT_IMGUI_INCLUDE_DIR "${DISTIMGUI_IMGUI_DIR}" CACHE PATH "" FORCE)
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

set(DISTIMGUILUA_GIT_REPOSITORY "https://github.com/Murlokotom/DistImGuiLua.git" CACHE STRING "DistImGuiLua repository URL")
set(DISTIMGUILUA_GIT_TAG "main" CACHE STRING "DistImGuiLua git revision")
if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_DISTIMGUILUA AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../DistImGuiLua/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_DISTIMGUILUA "${CMAKE_CURRENT_SOURCE_DIR}/../../../DistImGuiLua")
endif()
FetchContent_Declare(DistImGuiLua
    GIT_REPOSITORY "${DISTIMGUILUA_GIT_REPOSITORY}"
    GIT_TAG "${DISTIMGUILUA_GIT_TAG}")
FetchContent_MakeAvailable(DistImGuiLua)

set(DISTIMGUICT_GIT_REPOSITORY "https://github.com/Murlokotom/DistImGuiColorTextEdit.git" CACHE STRING "DistImGuiColorTextEdit repository URL")
set(DISTIMGUICT_GIT_TAG "main" CACHE STRING "DistImGuiColorTextEdit git revision")
if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_DISTIMGUICOLORTEXTEDIT AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../DistImGuiColorTextEdit/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_DISTIMGUICOLORTEXTEDIT "${CMAKE_CURRENT_SOURCE_DIR}/../../../DistImGuiColorTextEdit")
endif()
FetchContent_Declare(DistImGuiColorTextEdit
    GIT_REPOSITORY "${DISTIMGUICT_GIT_REPOSITORY}"
    GIT_TAG "${DISTIMGUICT_GIT_TAG}")
FetchContent_MakeAvailable(DistImGuiColorTextEdit)

set(DISTVNS_GIT_REPOSITORY "https://github.com/Murlokotom/DistVisualNodeSystem.git" CACHE STRING "DistVisualNodeSystem repository URL")
set(DISTVNS_GIT_TAG "main" CACHE STRING "DistVisualNodeSystem git revision")
if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_DISTVISUALNODESYSTEM AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../DistVisualNodeSystem/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_DISTVISUALNODESYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/../../../DistVisualNodeSystem")
endif()
FetchContent_Declare(DistVisualNodeSystem
    GIT_REPOSITORY "${DISTVNS_GIT_REPOSITORY}"
    GIT_TAG "${DISTVNS_GIT_TAG}")
FetchContent_MakeAvailable(DistVisualNodeSystem)

set(DISTRICHMD_GIT_REPOSITORY "https://github.com/Murlokotom/DistImGuiRichMd.git" CACHE STRING "DistImGuiRichMd repository URL")
set(DISTRICHMD_GIT_TAG "main" CACHE STRING "DistImGuiRichMd git revision")
if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_DISTIMGUIRICHMD AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../DistImGuiRichMd/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_DISTIMGUIRICHMD "${CMAKE_CURRENT_SOURCE_DIR}/../../../DistImGuiRichMd")
endif()
FetchContent_Declare(DistImGuiRichMd
    GIT_REPOSITORY "${DISTRICHMD_GIT_REPOSITORY}"
    GIT_TAG "${DISTRICHMD_GIT_TAG}")
FetchContent_MakeAvailable(DistImGuiRichMd)

add_executable(usertest main.cpp)
target_compile_definitions(usertest PRIVATE DISTIMGUILUA_IPLUGIN=1 DISTIMGUICOLORTEXTEDIT_IPLUGIN=1)
target_include_directories(usertest PRIVATE
    "${distimguilua_SOURCE_DIR}/include"
    "${DistImGuiColorTextEdit_SOURCE_DIR}/include")
target_compile_options(usertest PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(usertest PRIVATE
    DistImgui::runtime
    DistImgui::imgui_fonts_stb
    DistImgui::imgui_fonts_freetype
    DistImgui::dist_imgui_loader
    DistImgui::dist_imgui_host_services
    DistImgui::dist_imgui_widget_tunnel
    DistImgui::dist_imgui_abi)
foreach(_backend IN ITEMS backend_opengl3_glfw backend_dx11_win32)
    if(TARGET DistImgui::${_backend})
        target_link_libraries(usertest PRIVATE DistImgui::${_backend})
    elseif(TARGET ${_backend})
        target_link_libraries(usertest PRIVATE ${_backend})
    endif()
endforeach()
add_dependencies(usertest
    distimgui_lua_iplugin
    distimgui_colortextedit_iplugin
    distimgui_visualnodesystem_iplugin
    distimgui_richmd_iplugin)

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
        DistImgui::backend_opengl3_glfw
        DistImgui::backend_dx11_win32
        distimgui_lua_iplugin
        distimgui_colortextedit_iplugin
        distimgui_visualnodesystem_iplugin
        distimgui_richmd_iplugin)
    _usertest_copy_if_shared(usertest ${_dep})
endforeach()
add_custom_command(TARGET usertest POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/usertest.lua" "$<TARGET_FILE_DIR:usertest>"
    VERBATIM)

if(UNIX)
    set_target_properties(usertest PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
endif()
install(TARGETS usertest RUNTIME DESTINATION bin)
install(FILES usertest.lua DESTINATION bin)
distimgui_install_runtime_dependencies(bin)
