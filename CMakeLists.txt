cmake_minimum_required(VERSION 3.20)

project(distributed_imgui
    VERSION 0.1.0
    DESCRIPTION "Dear ImGui as independently buildable functional modules"
    LANGUAGES CXX)

# Must match DISTIMGUI_ABI_VERSION in include/dist/distimgui_module.h
set(DISTIMGUI_ABI_VERSION 1)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(DISTIMGUI_BUILD_TESTS "Build the golden demo test host" ON)
option(DISTIMGUI_BUILD_EXAMPLES "Build interactive examples" ON)
option(DISTIMGUI_BUILD_PLATFORM_GLFW "Build the GLFW platform module" ON)
option(DISTIMGUI_BUILD_RENDERER_GL3 "Build the OpenGL3 renderer module" ON)
option(DISTIMGUI_SHARED_RUNTIME
    "S3 spike: build imgui_core + imgui_widgets as one shared runtime library" OFF)
option(DISTIMGUI_MONOLITHIC
    "V1: build one dist_imgui shared library containing every module" OFF)
set(DISTIMGUI_BUNDLE_FONT "stb" CACHE STRING "Font rasterizer inside the monolithic bundle (stb|freetype)")

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(DistImguiModule)

distimgui_compute_abi_hash()

# Dependencies are resolved once, at top level, so imported targets are visible everywhere
# (imported targets are directory-scoped).
find_package(Freetype REQUIRED)
if(DISTIMGUI_BUILD_PLATFORM_GLFW)
    find_package(glfw3 REQUIRED)
endif()
if(DISTIMGUI_BUILD_RENDERER_GL3)
    find_package(OpenGL REQUIRED)
endif()

add_subdirectory(modules/dist_imgui_abi)

if(DISTIMGUI_MONOLITHIC AND (NOT DISTIMGUI_BUILD_PLATFORM_GLFW OR NOT DISTIMGUI_BUILD_RENDERER_GL3))
    message(FATAL_ERROR "distimgui: DISTIMGUI_MONOLITHIC bundles the GLFW platform and GL3 renderer; "
                        "DISTIMGUI_BUILD_PLATFORM_GLFW and DISTIMGUI_BUILD_RENDERER_GL3 must be ON")
endif()

if(DISTIMGUI_MONOLITHIC)
    add_subdirectory(modules/dist_imgui_bundle)
elseif(DISTIMGUI_SHARED_RUNTIME)
    add_subdirectory(modules/imgui_runtime)
else()
    add_subdirectory(modules/imgui_core)
    add_subdirectory(modules/imgui_widgets)
endif()

if(NOT DISTIMGUI_MONOLITHIC)
    add_subdirectory(modules/imgui_demo)
    add_subdirectory(modules/imgui_fonts_stb)
    add_subdirectory(modules/imgui_fonts_freetype)
    add_subdirectory(modules/imgui_renderer_null)
endif()

if(DISTIMGUI_BUILD_PLATFORM_GLFW AND NOT DISTIMGUI_MONOLITHIC)
    add_subdirectory(modules/imgui_platform_glfw)
endif()

if(DISTIMGUI_BUILD_RENDERER_GL3 AND NOT DISTIMGUI_MONOLITHIC)
    add_subdirectory(modules/imgui_renderer_gl3)
endif()

if(DISTIMGUI_BUILD_EXAMPLES AND DISTIMGUI_BUILD_PLATFORM_GLFW AND DISTIMGUI_BUILD_RENDERER_GL3)
    add_subdirectory(examples/glfw_gl3_multiview)
endif()

enable_testing()

if(DISTIMGUI_BUILD_TESTS)
    add_subdirectory(tests/host)
endif()
