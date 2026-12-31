cmake_minimum_required(VERSION 3.20)

project(distributed_imgui
    VERSION 0.3
    DESCRIPTION "Dear ImGui as independently buildable functional modules"
    LANGUAGES C CXX)

# --------------------------------------------------------------------------------------------------
# Options (doc/05-build-system.md)
# --------------------------------------------------------------------------------------------------
option(SINGLE_STATIC "Build everything into one static library (.a)" OFF)
option(SINGLE_SHARED "Build everything into one shared library (DLL/.so + import library)" ON)
option(SEPARATED_SHARED "Build the runtime, fonts, backend, ImPlot and ImPlot3D as separate shared libraries" OFF)

option(INCLUDE_IMPLOT "Include ImPlot" ON)
option(INCLUDE_IMPLOT3D "Include ImPlot3D" ON)

if(WIN32)
    set(_distimgui_default_backend "DX11_WIN32")
else()
    set(_distimgui_default_backend "OPENGL3_GLFW")
endif()
set(BACKEND "${_distimgui_default_backend}" CACHE STRING
    "Renderer/platform backend(s): OPENGL3_GLFW, DX11_WIN32, DX12_WIN32, VULKAN_GLFW, OPENGL3_WIN32, OPENGL2_GLFW")
option(BACKEND_PLUGIN "Build each selected backend as a non-isolated plugin DLL" OFF)
option(FONT_PLUGIN "Build the stb_truetype and freetype font facades as non-isolated plugin DLLs" OFF)
option(IPLUGIN_SUPPORT "Build the isolated-plugin infrastructure (loader, host services, UI tunnel, broker)" ON)
option(EXAMPLE "Build the demo application" ON)

set(IMGUI_DIR "" CACHE PATH "Dear ImGui source directory (contains imgui.cpp and imgui.h); empty downloads the pinned version")
set(IMPLOT_DIR "" CACHE PATH "ImPlot source directory; empty downloads the pinned version")
set(IMPLOT3D_DIR "" CACHE PATH "ImPlot3D source directory; empty downloads the pinned version")
set(CACHE_DIR "${CMAKE_BINARY_DIR}/_vendor" CACHE PATH "Download cache for third-party source archives")
set(DISTIMGUI_CXX_STANDARD 20 CACHE STRING "C++ standard used to build the modules (11, 14, 17, 20)")
option(DISTIMGUI_BUILD_TESTS "Build tests" ON)
option(DISTIMGUI_ENABLE_INSTALL "Install headers, libraries and the CMake package" ON)
set(DISTIMGUI_LIBCLANG "C:/msys64/ucrt64/bin" CACHE PATH "Directory containing libclang (widget tunnel generator)")

# Dear ImGui compile-time variants, emitted into the generated helper imconfig
# (doc/10-build-variants-guide.md, doc/02-abi-contract.md). Layout-affecting options must match
# between the host and every plugin/consumer that includes Dear ImGui headers.
option(DISTIMGUI_IMCONFIG_DRAW_IDX_32 "Use 32-bit ImDrawIdx (unsigned int) instead of the 16-bit default" ON)
option(DISTIMGUI_IMCONFIG_WCHAR32 "Use 32-bit ImWchar (IMGUI_USE_WCHAR32) for Unicode planes 1-16" OFF)
option(DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS "Disable Dear ImGui debug tools (IMGUI_DISABLE_DEBUG_TOOLS)" OFF)
option(DISTIMGUI_IMCONFIG_USE_LEGACY_CRC32_ADLER "Use legacy CRC32-adler ini checksums (IMGUI_USE_LEGACY_CRC32_ADLER)" OFF)
option(DISTIMGUI_IMCONFIG_DISABLE_SSE "Disable SSE intrinsics in Dear ImGui (IMGUI_DISABLE_SSE)" OFF)

# --------------------------------------------------------------------------------------------------
# Packing mode and validation
# --------------------------------------------------------------------------------------------------
if(SEPARATED_SHARED)
    set(DISTIMGUI_PACKING "SEPARATED_SHARED")
elseif(SINGLE_SHARED)
    set(DISTIMGUI_PACKING "SINGLE_SHARED")
elseif(SINGLE_STATIC)
    set(DISTIMGUI_PACKING "SINGLE_STATIC")
else()
    message(FATAL_ERROR "distimgui: enable one of SINGLE_STATIC, SINGLE_SHARED or SEPARATED_SHARED")
endif()

if(DISTIMGUI_PACKING STREQUAL "SINGLE_STATIC")
    if(BACKEND_PLUGIN)
        message(FATAL_ERROR "distimgui: BACKEND_PLUGIN requires SINGLE_SHARED or SEPARATED_SHARED")
    endif()
    if(FONT_PLUGIN)
        message(FATAL_ERROR "distimgui: FONT_PLUGIN requires SINGLE_SHARED or SEPARATED_SHARED")
    endif()
endif()

if(NOT DISTIMGUI_PACKING STREQUAL "SINGLE_STATIC" AND DISTIMGUI_CXX_STANDARD LESS 17)
    message(FATAL_ERROR "distimgui: shared and plugin builds require C++17 or newer (DISTIMGUI_CXX_STANDARD=${DISTIMGUI_CXX_STANDARD})")
endif()

set(CMAKE_CXX_STANDARD ${DISTIMGUI_CXX_STANDARD})
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    if(CMAKE_BUILD_TYPE)
        set(_distimgui_install_type "${CMAKE_BUILD_TYPE}")
    else()
        set(_distimgui_install_type "Debug")
    endif()
    set(CMAKE_INSTALL_PREFIX "${PROJECT_SOURCE_DIR}/exec/${_distimgui_install_type}" CACHE PATH "Install prefix" FORCE)
endif()
set(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT FALSE)

set(CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake" ${CMAKE_MODULE_PATH})
include(vendor_pins)
include(DistImguiRuntimeDeps)

# --------------------------------------------------------------------------------------------------
# Third-party sources
# --------------------------------------------------------------------------------------------------
function(_distimgui_fetch_pinned lib out_dir)
    string(TOUPPER "${lib}" _upper)
    set(_url "${DISTIMGUI_VENDOR_${_upper}_URL}")
    set(_hash "${DISTIMGUI_VENDOR_${_upper}_SHA256}")
    if(NOT _url OR NOT _hash)
        message(FATAL_ERROR "distimgui: no pin for ${lib} in cmake/vendor_pins.cmake")
    endif()
    set(_cache "${CACHE_DIR}/${lib}")
    set(_zip "${_cache}/${lib}.zip")
    set(_src "${_cache}/src")
    file(MAKE_DIRECTORY "${_cache}")
    if(EXISTS "${_zip}")
        file(SHA256 "${_zip}" _existing)
    else()
        set(_existing "")
    endif()
    if(NOT _existing STREQUAL _hash)
        message(STATUS "distimgui: downloading ${lib}: ${_url}")
        file(DOWNLOAD "${_url}" "${_zip}" EXPECTED_HASH "SHA256=${_hash}" STATUS _status TLS_VERIFY ON)
        list(GET _status 0 _code)
        list(GET _status 1 _message)
        if(NOT _code EQUAL 0)
            message(FATAL_ERROR "distimgui: cannot download ${lib}: ${_message}")
        endif()
    endif()
    if(NOT EXISTS "${_src}/.extracted")
        file(MAKE_DIRECTORY "${_src}")
        file(ARCHIVE_EXTRACT INPUT "${_zip}" DESTINATION "${_src}")
        file(WRITE "${_src}/.extracted" "1\n")
    endif()
    file(GLOB _candidates LIST_DIRECTORIES true "${_src}/*")
    set(_root "")
    foreach(_candidate IN LISTS _candidates)
        if(IS_DIRECTORY "${_candidate}")
            set(_root "${_candidate}")
        endif()
    endforeach()
    if(NOT _root)
        message(FATAL_ERROR "distimgui: the ${lib} archive has no root directory")
    endif()
    set(${out_dir} "${_root}" PARENT_SCOPE)
endfunction()

function(_distimgui_require_files root what)
    foreach(_file IN LISTS ARGN)
        if(NOT EXISTS "${root}/${_file}")
            message(FATAL_ERROR "distimgui: ${what} directory '${root}' does not contain ${_file}")
        endif()
    endforeach()
endfunction()

if(IMGUI_DIR)
    set(_imgui_root "${IMGUI_DIR}")
else()
    _distimgui_fetch_pinned(imgui _imgui_root)
endif()
_distimgui_require_files("${_imgui_root}" "Dear ImGui"
    imgui.cpp imgui.h imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp)
if(EXAMPLE)
    _distimgui_require_files("${_imgui_root}" "Dear ImGui" imgui_demo.cpp)
endif()
file(STRINGS "${_imgui_root}/imgui.h" _imgui_version_line REGEX "^#define IMGUI_VERSION_NUM[ \t]+[0-9]+")
string(REGEX MATCH "[0-9]+" DISTIMGUI_IMGUI_VERSION "${_imgui_version_line}")
if(NOT DISTIMGUI_IMGUI_VERSION)
    message(FATAL_ERROR "distimgui: cannot read IMGUI_VERSION_NUM from ${_imgui_root}/imgui.h")
endif()
if(DISTIMGUI_IMGUI_VERSION LESS 19310)
    message(FATAL_ERROR "distimgui: Dear ImGui 1.93.1 or newer is required (found IMGUI_VERSION_NUM=${DISTIMGUI_IMGUI_VERSION} in ${_imgui_root})")
endif()
set(DISTIMGUI_IMGUI_DIR "${_imgui_root}" CACHE INTERNAL "Resolved Dear ImGui source directory")

if(INCLUDE_IMPLOT)
    if(IMPLOT_DIR)
        set(_implot_root "${IMPLOT_DIR}")
    else()
        _distimgui_fetch_pinned(implot _implot_root)
    endif()
    _distimgui_require_files("${_implot_root}" "ImPlot" implot.cpp implot.h implot_items.cpp implot_demo.cpp)
    set(DISTIMGUI_IMPLOT_DIR "${_implot_root}")
endif()

if(INCLUDE_IMPLOT3D)
    if(IMPLOT3D_DIR)
        set(_implot3d_root "${IMPLOT3D_DIR}")
    else()
        _distimgui_fetch_pinned(implot3d _implot3d_root)
    endif()
    _distimgui_require_files("${_implot3d_root}" "ImPlot3D"
        implot3d.cpp implot3d.h implot3d_items.cpp implot3d_meshes.cpp implot3d_demo.cpp)
    set(DISTIMGUI_IMPLOT3D_DIR "${_implot3d_root}")
endif()

# --------------------------------------------------------------------------------------------------
# ABI hash / config header
# --------------------------------------------------------------------------------------------------
file(STRINGS "${PROJECT_SOURCE_DIR}/include/dist/distimgui_module.h" _distimgui_abi_define
     REGEX "^#define DISTIMGUI_ABI_VERSION[ \t]+[0-9]+")
string(REGEX MATCH "[0-9]+" DISTIMGUI_ABI_VERSION "${_distimgui_abi_define}")
if(NOT DISTIMGUI_ABI_VERSION)
    message(FATAL_ERROR "distimgui: cannot read DISTIMGUI_ABI_VERSION")
endif()

set(DISTIMGUI_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${DISTIMGUI_GENERATED_DIR}/dist")

# Boolean helpers for the generated Dear ImGui helper imconfig. The upstream imconfig.h stays
# untouched; imgui.h includes this file first through IMGUI_USER_CONFIG="distimgui_imconfig.h".
function(_distimgui_imconfig_value option out_value)
    if(${option})
        set(${out_value} 1 PARENT_SCOPE)
    else()
        set(${out_value} 0 PARENT_SCOPE)
    endif()
endfunction()
_distimgui_imconfig_value(DISTIMGUI_IMCONFIG_DRAW_IDX_32 _imconfig_draw_idx_32)
_distimgui_imconfig_value(DISTIMGUI_IMCONFIG_WCHAR32 _imconfig_wchar32)
_distimgui_imconfig_value(DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS _imconfig_disable_debug_tools)
_distimgui_imconfig_value(DISTIMGUI_IMCONFIG_USE_LEGACY_CRC32_ADLER _imconfig_legacy_crc32_adler)
_distimgui_imconfig_value(DISTIMGUI_IMCONFIG_DISABLE_SSE _imconfig_disable_sse)
set(_imconfig_header "${DISTIMGUI_GENERATED_DIR}/distimgui_imconfig.h")
set(_imconfig_defines "")
if(_imconfig_draw_idx_32)
    string(APPEND _imconfig_defines "#define ImDrawIdx unsigned int\n")
endif()
if(_imconfig_wchar32)
    string(APPEND _imconfig_defines "#define IMGUI_USE_WCHAR32\n")
endif()
if(_imconfig_disable_debug_tools)
    string(APPEND _imconfig_defines "#define IMGUI_DISABLE_DEBUG_TOOLS\n")
endif()
if(_imconfig_legacy_crc32_adler)
    string(APPEND _imconfig_defines "#define IMGUI_USE_LEGACY_CRC32_ADLER\n")
endif()
if(_imconfig_disable_sse)
    string(APPEND _imconfig_defines "#define IMGUI_DISABLE_SSE\n")
endif()
file(WRITE "${_imconfig_header}"
"/* GENERATED by distimgui - do not edit.
 *
 * Dear ImGui compile-time configuration. imgui.h includes this header first through
 * IMGUI_USER_CONFIG=\"distimgui_imconfig.h\" and then the untouched upstream imconfig.h.
 * These options are part of the host/plugin ABI: rebuild the host and every plugin against the
 * same DistImgui package. See doc/10-build-variants-guide.md.
 */
#pragma once
#define DISTIMGUI_IMCONFIG_DRAW_IDX_32 ${_imconfig_draw_idx_32}
#define DISTIMGUI_IMCONFIG_WCHAR32 ${_imconfig_wchar32}
#define DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS ${_imconfig_disable_debug_tools}
#define DISTIMGUI_IMCONFIG_USE_LEGACY_CRC32_ADLER ${_imconfig_legacy_crc32_adler}
#define DISTIMGUI_IMCONFIG_DISABLE_SSE ${_imconfig_disable_sse}
${_imconfig_defines}")

set(_imconfig_summary
    "DRAW_IDX_32=${_imconfig_draw_idx_32};WCHAR32=${_imconfig_wchar32};DISABLE_DEBUG_TOOLS=${_imconfig_disable_debug_tools};LEGACY_CRC32_ADLER=${_imconfig_legacy_crc32_adler};DISABLE_SSE=${_imconfig_disable_sse}")

set(_abi_blob "${DISTIMGUI_GENERATED_DIR}/abi_input.bin")
file(REMOVE "${_abi_blob}")
string(CONCAT _abi_profile
    "DISTIMGUI_ABI_VERSION=${DISTIMGUI_ABI_VERSION}"
    ";IMGUI_BRANCH=docking"
    ";IMGUI_VERSION_NUM=${DISTIMGUI_IMGUI_VERSION}"
    ";CXX_STANDARD=${DISTIMGUI_CXX_STANDARD}"
    ";POINTER_SIZE=${CMAKE_SIZEOF_VOID_P}"
    ";CXX_ABI=itanium"
    ";IMCONFIG=${_imconfig_summary}")
foreach(_input "${DISTIMGUI_IMGUI_DIR}/imgui.h" "${DISTIMGUI_IMGUI_DIR}/imconfig.h" "${DISTIMGUI_IMGUI_DIR}/imgui_internal.h" "${_imconfig_header}")
    if(NOT EXISTS "${_input}")
        message(FATAL_ERROR "distimgui: ABI hash input missing: ${_input}")
    endif()
    file(READ "${_input}" _content)
    file(APPEND "${_abi_blob}" "${_content}")
endforeach()
file(APPEND "${_abi_blob}" "\n${_abi_profile}\n")
file(SHA256 "${_abi_blob}" DISTIMGUI_ABI_HASH)
set(DISTIMGUI_ABI_HASH_SOURCE "${DISTIMGUI_GENERATED_DIR}/distimgui_abi_hash.cpp")
file(WRITE "${DISTIMGUI_ABI_HASH_SOURCE}"
"// GENERATED - do not edit.
#include \"imgui.h\"
#include \"dist/distimgui_module.h\"
namespace
{
const char* const kAbiHash = \"${DISTIMGUI_ABI_HASH}\";
const char* const kBuildProfile = \"${_abi_profile}\";
}
extern \"C\" const char* distimgui_abi_hash(void) { return kAbiHash; }
extern \"C\" uint32_t distimgui_abi_version(void) { return DISTIMGUI_ABI_VERSION; }
extern \"C\" const char* distimgui_build_profile(void) { return kBuildProfile; }
extern \"C\" uint32_t distimgui_imgui_version(void) { return IMGUI_VERSION_NUM; }
extern \"C\" uint32_t distimgui_host_features(void)
{
    uint32_t features = 0;
#if defined(IMGUI_HAS_DOCK)
    features |= DISTIMGUI_FEATURE_DOCKING;
#endif
#if defined(IMGUI_HAS_VIEWPORT)
    features |= DISTIMGUI_FEATURE_VIEWPORTS;
#endif
#if !defined(IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
    features |= DISTIMGUI_FEATURE_OBSOLETE_API;
#endif
#if !defined(IMGUI_DISABLE_DEMO_WINDOWS)
    features |= DISTIMGUI_FEATURE_DEMO;
#endif
#if defined(IMGUI_ENABLE_FREETYPE)
    features |= DISTIMGUI_FEATURE_FREETYPE;
#endif
    return features;
}
")

# Config header is generated after option validation.

# --------------------------------------------------------------------------------------------------
# Dependencies and backend selection
# --------------------------------------------------------------------------------------------------
find_package(Freetype REQUIRED)
set(DISTIMGUI_PACKAGE_NEEDS_FREETYPE ON)

function(_distimgui_backend_available id out_available out_display out_platform out_renderer out_defs out_libs)
    set(_available FALSE)
    set(_display "")
    set(_platform "")
    set(_renderer "")
    set(_defs "")
    set(_libs "")
    if(id STREQUAL "OPENGL3_GLFW" OR id STREQUAL "OPENGL2_GLFW")
        find_package(glfw3 QUIET)
        find_package(OpenGL QUIET)
        if(glfw3_FOUND AND OpenGL_FOUND)
            set(_available TRUE)
        endif()
        set(_display "${PROJECT_SOURCE_DIR}/modules/imgui_display_glfw_gl3/display_glfw_gl3.cpp")
        set(_platform "${PROJECT_SOURCE_DIR}/modules/imgui_platform_glfw/platform_glfw.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_glfw.cpp")
        if(id STREQUAL "OPENGL3_GLFW")
            set(_renderer "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_gl3/renderer_gl3.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_opengl3.cpp")
        else()
            set(_renderer "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_gl2/renderer_gl2.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_opengl2.cpp")
            set(_defs "DISTIMGUI_GL_LEGACY")
        endif()
        set(_libs "glfw;OpenGL::GL")
    elseif(id STREQUAL "DX11_WIN32")
        if(WIN32)
            set(_available TRUE)
        endif()
        set(_display "${PROJECT_SOURCE_DIR}/modules/imgui_display_win32_dx11/display_win32_dx11.cpp")
        set(_platform "${PROJECT_SOURCE_DIR}/modules/imgui_platform_win32/platform_win32.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_win32.cpp")
        set(_renderer "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_dx11/renderer_dx11.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_dx11.cpp")
        set(_defs "")
        set(_libs "d3d11;dxgi;d3dcompiler;dwmapi")
    elseif(id STREQUAL "DX12_WIN32")
        if(WIN32)
            set(_available TRUE)
        endif()
        set(_display "${PROJECT_SOURCE_DIR}/modules/imgui_display_win32_dx12/display_win32_dx12.cpp")
        set(_platform "${PROJECT_SOURCE_DIR}/modules/imgui_platform_win32/platform_win32.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_win32.cpp")
        set(_renderer "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_dx12/renderer_dx12.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_dx12.cpp")
        set(_defs "")
        set(_libs "d3d12;dxgi;d3dcompiler;dwmapi")
    elseif(id STREQUAL "OPENGL3_WIN32")
        if(WIN32)
            find_package(OpenGL QUIET)
            if(OpenGL_FOUND)
                set(_available TRUE)
            endif()
        endif()
        set(_display "${PROJECT_SOURCE_DIR}/modules/imgui_display_win32_gl3/display_win32_gl3.cpp")
        set(_platform "${PROJECT_SOURCE_DIR}/modules/imgui_platform_win32/platform_win32.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_win32.cpp")
        set(_renderer "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_gl3/renderer_gl3.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_opengl3.cpp")
        set(_defs "")
        set(_libs "OpenGL::GL;dwmapi")
    elseif(id STREQUAL "VULKAN_GLFW")
        find_package(glfw3 QUIET)
        find_package(Vulkan QUIET)
        if(glfw3_FOUND AND Vulkan_FOUND)
            set(_available TRUE)
        endif()
        set(_display "${PROJECT_SOURCE_DIR}/modules/imgui_display_glfw_vulkan/display_glfw_vulkan.cpp")
        set(_platform "${PROJECT_SOURCE_DIR}/modules/imgui_platform_glfw/platform_glfw.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_glfw.cpp")
        set(_renderer "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_vulkan/renderer_vulkan.cpp;${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_vulkan.cpp")
        set(_defs "DISTIMGUI_HAVE_VULKAN")
        set(_libs "glfw;Vulkan::Vulkan")
    endif()
    set(${out_available} ${_available} PARENT_SCOPE)
    set(${out_display} "${_display}" PARENT_SCOPE)
    set(${out_platform} "${_platform}" PARENT_SCOPE)
    set(${out_renderer} "${_renderer}" PARENT_SCOPE)
    set(${out_defs} "${_defs}" PARENT_SCOPE)
    set(${out_libs} "${_libs}" PARENT_SCOPE)
endfunction()

string(REPLACE "," ";" _backend_list "${BACKEND}")
set(DISTIMGUI_BACKENDS "")
set(DISTIMGUI_BACKEND_DATA "")
foreach(_raw IN LISTS _backend_list)
    string(STRIP "${_raw}" _item)
    if(_item STREQUAL "")
        continue()
    endif()
    if(_item MATCHES "\\+")
        message(WARNING "distimgui: BACKEND='${_item}' uses '+'; canonical names use '_' (e.g. OPENGL3_GLFW)")
        string(REPLACE "+" "_" _item "${_item}")
    endif()
    string(TOUPPER "${_item}" _id)
    set(_known FALSE)
    foreach(_candidate OPENGL3_GLFW DX11_WIN32 DX12_WIN32 VULKAN_GLFW OPENGL3_WIN32 OPENGL2_GLFW)
        if(_id STREQUAL _candidate)
            set(_known TRUE)
        endif()
    endforeach()
    if(NOT _known)
        message(WARNING "distimgui: ignoring unknown backend '${_raw}'")
        continue()
    endif()
    _distimgui_backend_available(${_id} _avail _display _platform _renderer _defs _libs)
    if(NOT _avail)
        message(WARNING "distimgui: ignoring backend '${_id}' (not available in this build environment)")
        continue()
    endif()
    list(APPEND DISTIMGUI_BACKENDS "${_id}")
endforeach()
list(LENGTH DISTIMGUI_BACKENDS _backend_count)
if(_backend_count EQUAL 0)
    message(FATAL_ERROR "distimgui: no usable backend selected (BACKEND='${BACKEND}')")
endif()
if(NOT BACKEND_PLUGIN AND _backend_count GREATER 1)
    list(GET DISTIMGUI_BACKENDS 0 _first_backend)
    message(WARNING "distimgui: BACKEND_PLUGIN=OFF uses only the first backend '${_first_backend}'; enable BACKEND_PLUGIN for multiple backends")
    set(DISTIMGUI_BACKENDS "${_first_backend}")
endif()
list(GET DISTIMGUI_BACKENDS 0 DISTIMGUI_FIRST_BACKEND)
_distimgui_backend_available(${DISTIMGUI_FIRST_BACKEND} _avail DISTIMGUI_FIRST_DISPLAY DISTIMGUI_FIRST_PLATFORM DISTIMGUI_FIRST_RENDERER DISTIMGUI_FIRST_BACKEND_DEFS DISTIMGUI_FIRST_BACKEND_LIBS)

set(DISTIMGUI_PACKAGE_NEEDS_GLFW OFF)
set(DISTIMGUI_PACKAGE_NEEDS_OPENGL OFF)
set(DISTIMGUI_PACKAGE_NEEDS_VULKAN OFF)
foreach(_selected_backend IN LISTS DISTIMGUI_BACKENDS)
    if(_selected_backend STREQUAL "OPENGL3_GLFW" OR _selected_backend STREQUAL "OPENGL2_GLFW")
        set(DISTIMGUI_PACKAGE_NEEDS_GLFW ON)
        set(DISTIMGUI_PACKAGE_NEEDS_OPENGL ON)
    elseif(_selected_backend STREQUAL "VULKAN_GLFW")
        set(DISTIMGUI_PACKAGE_NEEDS_GLFW ON)
        set(DISTIMGUI_PACKAGE_NEEDS_VULKAN ON)
    elseif(_selected_backend STREQUAL "OPENGL3_WIN32")
        set(DISTIMGUI_PACKAGE_NEEDS_OPENGL ON)
    endif()
endforeach()

if(IPLUGIN_SUPPORT OR DISTIMGUI_BUILD_TESTS)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
endif()

# Trusted Dear ImGui plugin table and ABI probe (ADR 0023). Generated at configure time because
# the host services and loader compile the generated headers and sources directly.
if(IPLUGIN_SUPPORT OR DISTIMGUI_BUILD_TESTS)
    set(DISTIMGUI_TRUSTED_GEN_DIR "${DISTIMGUI_GENERATED_DIR}/host")
    file(MAKE_DIRECTORY "${DISTIMGUI_TRUSTED_GEN_DIR}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${PROJECT_SOURCE_DIR}/tools/gen_trusted_imgui.py")
    execute_process(
        COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/gen_trusted_imgui.py"
                --clang-lib "${DISTIMGUI_LIBCLANG}"
                --out "${DISTIMGUI_TRUSTED_GEN_DIR}"
                --vendor "${DISTIMGUI_IMGUI_DIR}"
                --imconfig-dir "${DISTIMGUI_GENERATED_DIR}"
        RESULT_VARIABLE _trusted_gen_result
        OUTPUT_VARIABLE _trusted_gen_output
        ERROR_VARIABLE _trusted_gen_error)
    if(NOT _trusted_gen_result EQUAL 0)
        message(FATAL_ERROR "distimgui: trusted ImGui generator failed: ${_trusted_gen_output}${_trusted_gen_error}")
    endif()
    message(STATUS "distimgui: ${_trusted_gen_output}")
endif()

# Config header values (written after options are validated)
set(IPLUGIN_SUPPORT_VALUE 0)
if(IPLUGIN_SUPPORT)
    set(IPLUGIN_SUPPORT_VALUE 1)
endif()
set(BACKEND_PLUGIN_VALUE 0)
if(BACKEND_PLUGIN)
    set(BACKEND_PLUGIN_VALUE 1)
endif()
set(FONT_PLUGIN_VALUE 0)
if(FONT_PLUGIN)
    set(FONT_PLUGIN_VALUE 1)
endif()
set(INCLUDE_IMPLOT_VALUE 0)
if(INCLUDE_IMPLOT)
    set(INCLUDE_IMPLOT_VALUE 1)
endif()
set(INCLUDE_IMPLOT3D_VALUE 0)
if(INCLUDE_IMPLOT3D)
    set(INCLUDE_IMPLOT3D_VALUE 1)
endif()
set(_config_header "${DISTIMGUI_GENERATED_DIR}/dist/distimgui_config.h")
file(WRITE "${_config_header}"
"#pragma once
/* GENERATED by the distimgui build. */
#define DISTIMGUI_ABI_HASH \"${DISTIMGUI_ABI_HASH}\"\n#define DISTIMGUI_PACKING_NAME \"${DISTIMGUI_PACKING}\"
#define DISTIMGUI_IMGUI_VERSION ${DISTIMGUI_IMGUI_VERSION}
#define DISTIMGUI_CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
#define DISTIMGUI_IPLUGIN_SUPPORT ${IPLUGIN_SUPPORT_VALUE}
#define DISTIMGUI_BACKEND_PLUGIN ${BACKEND_PLUGIN_VALUE}
#define DISTIMGUI_FONT_PLUGIN ${FONT_PLUGIN_VALUE}
#define DISTIMGUI_INCLUDE_IMPLOT ${INCLUDE_IMPLOT_VALUE}
#define DISTIMGUI_INCLUDE_IMPLOT3D ${INCLUDE_IMPLOT3D_VALUE}
#define DISTIMGUI_IMCONFIG_DRAW_IDX_32 ${_imconfig_draw_idx_32}
#define DISTIMGUI_IMCONFIG_WCHAR32 ${_imconfig_wchar32}
#define DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS ${_imconfig_disable_debug_tools}
#define DISTIMGUI_IMCONFIG_USE_LEGACY_CRC32_ADLER ${_imconfig_legacy_crc32_adler}
#define DISTIMGUI_IMCONFIG_DISABLE_SSE ${_imconfig_disable_sse}
")

# --------------------------------------------------------------------------------------------------
# Dear ImGui compile-time configuration target
# --------------------------------------------------------------------------------------------------
# Every target compiling Dear ImGui headers (including isolated plugins that only use types) links
# this interface target so IMGUI_USER_CONFIG and the generated header resolve identically.
add_library(imgui_config INTERFACE)
target_include_directories(imgui_config INTERFACE
    "$<BUILD_INTERFACE:${DISTIMGUI_GENERATED_DIR}>"
    "$<INSTALL_INTERFACE:include/third_party/imgui>")
target_compile_definitions(imgui_config INTERFACE "IMGUI_USER_CONFIG=\"distimgui_imconfig.h\"")

# --------------------------------------------------------------------------------------------------
# Helper functions
# --------------------------------------------------------------------------------------------------
set(DISTIMGUI_INSTALL_TARGETS "")
list(APPEND DISTIMGUI_INSTALL_TARGETS imgui_config)
set(DISTIMGUI_RUNTIME_SHARED_TARGETS "")

function(distimgui_apply_common_props target)
    target_compile_features(${target} PUBLIC cxx_std_11)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON)
    target_include_directories(${target} PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        "$<BUILD_INTERFACE:${DISTIMGUI_GENERATED_DIR}>"
        "$<BUILD_INTERFACE:${DISTIMGUI_IMGUI_DIR}>"
        "$<INSTALL_INTERFACE:include>"
        "$<INSTALL_INTERFACE:include/third_party/imgui>")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(${target} PRIVATE IMGUI_DEFINE_MATH_OPERATORS)
    target_link_libraries(${target} PUBLIC imgui_config)
endfunction()

function(distimgui_silence_third_party_sources)
    foreach(_source IN LISTS ARGN)
        if(_source MATCHES "^${DISTIMGUI_IMGUI_DIR}/" OR
           (DEFINED DISTIMGUI_IMPLOT_DIR AND _source MATCHES "^${DISTIMGUI_IMPLOT_DIR}/") OR
           (DEFINED DISTIMGUI_IMPLOT3D_DIR AND _source MATCHES "^${DISTIMGUI_IMPLOT3D_DIR}/"))
            set_source_files_properties("${_source}" PROPERTIES COMPILE_OPTIONS "-w")
        endif()
    endforeach()
endfunction()

function(distimgui_export_all target)
    if(WIN32)
        target_link_options(${target} PRIVATE -Wl,--export-all-symbols -Wl,--enable-runtime-pseudo-reloc)
    endif()
endfunction()

function(distimgui_require_symbol target symbol)
    if(WIN32)
        target_link_options(${target} INTERFACE "-Wl,--undefined=${symbol}")
    else()
        # ELF linkers default to --as-needed on many distributions; keep the plugin DSO needed so
        # its static registrar runs at load time.
        target_link_options(${target} INTERFACE "-Wl,-u,${symbol}" "-Wl,--no-as-needed")
    endif()
endfunction()

function(distimgui_interface_alias alias target)
    if(NOT TARGET ${alias})
        add_library(${alias} INTERFACE)
        target_link_libraries(${alias} INTERFACE ${target})
        set_property(GLOBAL APPEND PROPERTY DISTIMGUI_INTERFACE_ALIASES ${alias})
    endif()
endfunction()

function(distimgui_copy_runtime_dlls target)
    foreach(_dep IN LISTS ARGN)
        if(TARGET ${_dep})
            get_target_property(_type ${_dep} TYPE)
            if(_type STREQUAL "SHARED_LIBRARY")
                # The library must be fully linked before the POST_BUILD copy runs.
                add_dependencies(${target} ${_dep})
                add_custom_command(TARGET ${target} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                            $<TARGET_FILE:${_dep}> $<TARGET_FILE_DIR:${target}>
                    VERBATIM)
            endif()
        endif()
    endforeach()
endfunction()

# --------------------------------------------------------------------------------------------------
# Runtime sources
# --------------------------------------------------------------------------------------------------
set(DISTIMGUI_CORE_SOURCES
    "${DISTIMGUI_IMGUI_DIR}/imgui.cpp"
    "${DISTIMGUI_IMGUI_DIR}/imgui_draw.cpp"
    "${DISTIMGUI_IMGUI_DIR}/imgui_tables.cpp"
    "${DISTIMGUI_IMGUI_DIR}/imgui_widgets.cpp"
    "${DISTIMGUI_IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp")
set(DISTIMGUI_FONT_STB_SOURCES "${PROJECT_SOURCE_DIR}/modules/imgui_fonts_stb/fonts_stb.cpp")
set(DISTIMGUI_FONT_FREETYPE_SOURCES
    "${PROJECT_SOURCE_DIR}/modules/imgui_fonts_freetype/fonts_freetype.cpp"
    "${DISTIMGUI_IMGUI_DIR}/misc/freetype/imgui_freetype.cpp")
set(DISTIMGUI_FONTS_REGISTRY_SOURCE "${PROJECT_SOURCE_DIR}/modules/imgui_fonts_registry/fonts_registry.cpp")
set(DISTIMGUI_BACKEND_REGISTRY_SOURCE "${PROJECT_SOURCE_DIR}/modules/dist_imgui_backend/backend_registry.cpp")
set(DISTIMGUI_BACKEND_REGISTER_SOURCE "${PROJECT_SOURCE_DIR}/modules/dist_imgui_backend/backend_register.cpp")
set(DISTIMGUI_NULL_RENDERER_SOURCES
    "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_null/renderer_null.cpp"
    "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_null/imgui_impl_null.cpp")
set(DISTIMGUI_ABI_SOURCES "${PROJECT_SOURCE_DIR}/modules/dist_imgui_abi/compat.cpp" "${DISTIMGUI_ABI_HASH_SOURCE}")
set(DISTIMGUI_SCREENSHOT_SOURCE "${PROJECT_SOURCE_DIR}/modules/dist_imgui_screenshot/screenshot_bmp.cpp")
if(INCLUDE_IMPLOT)
    set(DISTIMGUI_IMPLOT_SOURCES
        "${PROJECT_SOURCE_DIR}/modules/imgui_ext_implot/ext_implot.cpp"
        "${DISTIMGUI_IMPLOT_DIR}/implot.cpp"
        "${DISTIMGUI_IMPLOT_DIR}/implot_items.cpp"
        "${DISTIMGUI_IMPLOT_DIR}/implot_demo.cpp")
endif()
if(INCLUDE_IMPLOT3D)
    set(DISTIMGUI_IMPLOT3D_SOURCES
        "${PROJECT_SOURCE_DIR}/modules/imgui_ext_implot3d/ext_implot3d.cpp"
        "${DISTIMGUI_IMPLOT3D_DIR}/implot3d.cpp"
        "${DISTIMGUI_IMPLOT3D_DIR}/implot3d_items.cpp"
        "${DISTIMGUI_IMPLOT3D_DIR}/implot3d_meshes.cpp"
        "${DISTIMGUI_IMPLOT3D_DIR}/implot3d_demo.cpp")
endif()
set(DISTIMGUI_LOADER_SOURCES
    "${PROJECT_SOURCE_DIR}/src/loader/loader.cpp"
    "${DISTIMGUI_TRUSTED_GEN_DIR}/distimgui_imgui_abi_probe.cpp")
set(DISTIMGUI_WIDGET_TUNNEL_SOURCES
    "${PROJECT_SOURCE_DIR}/src/widget_tunnel/tunnel.cpp"
    "${PROJECT_SOURCE_DIR}/src/widget_tunnel/registry.cpp")
set(DISTIMGUI_HOST_SERVICES_SOURCES
    "${PROJECT_SOURCE_DIR}/src/host_services/host_services.cpp"
    "${PROJECT_SOURCE_DIR}/src/host_services/ui_tunnel.cpp"
    "${DISTIMGUI_TRUSTED_GEN_DIR}/distimgui_imgui_host_table.cpp")
set(DISTIMGUI_BROKER_CLIENT_SOURCES
    "${PROJECT_SOURCE_DIR}/src/broker_client/broker_client.cpp"
    "${PROJECT_SOURCE_DIR}/src/broker_client/ui_dispatch.cpp")
set(DISTIMGUI_BROKER_SOURCES
    "${PROJECT_SOURCE_DIR}/src/broker/main.cpp"
    "${PROJECT_SOURCE_DIR}/src/broker/ui_shim.cpp")

function(_distimgui_backend_compile_defs id lower combined out_defs)
    set(_defs
        "DISTIMGUI_NO_RENDERER_CAPS"
        "distimgui_display_create=distimgui_backend_${lower}_display_create"
        "distimgui_display_new_frame=distimgui_backend_${lower}_display_new_frame"
        "distimgui_display_present=distimgui_backend_${lower}_display_present"
        "distimgui_display_size=distimgui_backend_${lower}_display_size"
        "distimgui_display_run=distimgui_backend_${lower}_display_run"
        "distimgui_display_destroy=distimgui_backend_${lower}_display_destroy"
        "distimgui_display_screenshot=distimgui_backend_${lower}_display_screenshot"
        "distimgui_display_screenshot_rgba=distimgui_backend_${lower}_display_screenshot_rgba"
        "distimgui_display_set_fullscreen=distimgui_backend_${lower}_display_set_fullscreen"
        "distimgui_display_is_fullscreen=distimgui_backend_${lower}_display_is_fullscreen")
    if(combined)
        list(APPEND _defs
            "distimgui_platform_window_create=distimgui_backend_${lower}_platform_window_create"
            "distimgui_platform_native_handle=distimgui_backend_${lower}_platform_native_handle"
            "distimgui_platform_create_vulkan_surface=distimgui_backend_${lower}_platform_create_vulkan_surface"
            "distimgui_platform_window_destroy=distimgui_backend_${lower}_platform_window_destroy"
            "distimgui_platform_poll_events=distimgui_backend_${lower}_platform_poll_events"
            "distimgui_platform_make_context_current=distimgui_backend_${lower}_platform_make_context_current"
            "distimgui_platform_get_framebuffer_size=distimgui_backend_${lower}_platform_get_framebuffer_size"
            "distimgui_platform_swap_buffers=distimgui_backend_${lower}_platform_swap_buffers"
            "distimgui_platform_init=distimgui_backend_${lower}_platform_init"
            "distimgui_platform_enable_viewports=distimgui_backend_${lower}_platform_enable_viewports"
            "distimgui_platform_new_frame=distimgui_backend_${lower}_platform_new_frame"
            "distimgui_platform_handle_message=distimgui_backend_${lower}_platform_handle_message"
            "distimgui_platform_update_windows=distimgui_backend_${lower}_platform_update_windows"
            "distimgui_platform_shutdown=distimgui_backend_${lower}_platform_shutdown"
            "distimgui_renderer_init=distimgui_backend_${lower}_renderer_init"
            "distimgui_renderer_new_frame=distimgui_backend_${lower}_renderer_new_frame"
            "distimgui_renderer_render_draw_data=distimgui_backend_${lower}_renderer_render_draw_data"
            "distimgui_renderer_shutdown=distimgui_backend_${lower}_renderer_shutdown")
    endif()
    set(${out_defs} ${_defs} PARENT_SCOPE)
endfunction()

# --------------------------------------------------------------------------------------------------
# Runtime target
# --------------------------------------------------------------------------------------------------
set(DISTIMGUI_DEMO_SOURCES
    "${PROJECT_SOURCE_DIR}/modules/imgui_demo/demo_window.cpp"
    "${DISTIMGUI_IMGUI_DIR}/imgui_demo.cpp")
set(DISTIMGUI_TEXTURE_SOURCE "${PROJECT_SOURCE_DIR}/modules/dist_imgui_texture/texture_convert.cpp")
set(DISTIMGUI_RUNTIME_SOURCES ${DISTIMGUI_CORE_SOURCES} ${DISTIMGUI_DEMO_SOURCES} ${DISTIMGUI_FONTS_REGISTRY_SOURCE} ${DISTIMGUI_BACKEND_REGISTRY_SOURCE} ${DISTIMGUI_TEXTURE_SOURCE})
set(DISTIMGUI_RUNTIME_EXTRA_INCLUDE_DIRS "")
set(DISTIMGUI_RUNTIME_DEPS "")
set(DISTIMGUI_RUNTIME_DEFS "")
set(DISTIMGUI_RUNTIME_TARGET "")

if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
    add_library(imgui_runtime SHARED ${DISTIMGUI_RUNTIME_SOURCES})
    set(DISTIMGUI_RUNTIME_TARGET imgui_runtime)
    set_target_properties(imgui_runtime PROPERTIES EXPORT_NAME runtime OUTPUT_NAME imgui_runtime)
    distimgui_apply_common_props(imgui_runtime)
    distimgui_export_all(imgui_runtime)
    add_library(dist_imgui_abi STATIC ${DISTIMGUI_ABI_SOURCES})
    distimgui_apply_common_props(dist_imgui_abi)
    target_include_directories(dist_imgui_abi SYSTEM PRIVATE "${DISTIMGUI_IMGUI_DIR}")
    target_link_libraries(imgui_runtime PUBLIC dist_imgui_abi)
    list(APPEND DISTIMGUI_INSTALL_TARGETS imgui_runtime dist_imgui_abi)
    list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS imgui_runtime)
else()
    if(DISTIMGUI_PACKING STREQUAL "SINGLE_STATIC")
        add_library(distimgui STATIC ${DISTIMGUI_RUNTIME_SOURCES})
    else()
        add_library(distimgui SHARED ${DISTIMGUI_RUNTIME_SOURCES})
    endif()
    set(DISTIMGUI_RUNTIME_TARGET distimgui)
    set_target_properties(distimgui PROPERTIES EXPORT_NAME runtime OUTPUT_NAME distimgui)
    distimgui_apply_common_props(distimgui)
    if(DISTIMGUI_PACKING STREQUAL "SINGLE_SHARED")
        distimgui_export_all(distimgui)
        list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS distimgui)
    else()
        # Registration is performed by static initializers in objects that nothing references
        # directly; force those objects out of the archive.
        foreach(_symbol distimgui_backend_register_builtin distimgui_fonts_apply_stb distimgui_fonts_apply_freetype)
            if(WIN32)
                target_link_options(distimgui INTERFACE "-Wl,--undefined=${_symbol}")
            else()
                target_link_options(distimgui INTERFACE "-Wl,-u,${_symbol}")
            endif()
        endforeach()
    endif()
    list(APPEND DISTIMGUI_INSTALL_TARGETS distimgui)
endif()

set(DISTIMGUI_RUNTIME_SOURCE_LIST ${DISTIMGUI_RUNTIME_SOURCES})

if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
    # Fonts, backend, plots and isolated-plugin host support are separate binaries in this mode.
else()
    # Fonts: compiled into the single runtime unless FONT_PLUGIN moved them to plugin DLLs.
    if(DISTIMGUI_PACKING STREQUAL "SINGLE_STATIC" OR NOT FONT_PLUGIN)
        list(APPEND DISTIMGUI_RUNTIME_SOURCE_LIST ${DISTIMGUI_FONT_STB_SOURCES} ${DISTIMGUI_FONT_FREETYPE_SOURCES})
        target_include_directories(${DISTIMGUI_RUNTIME_TARGET} PRIVATE "${DISTIMGUI_IMGUI_DIR}/misc/freetype")
        target_link_libraries(${DISTIMGUI_RUNTIME_TARGET} PUBLIC Freetype::Freetype)
    endif()
    # NULL renderer is always available for tests and headless consumers.
    list(APPEND DISTIMGUI_RUNTIME_SOURCE_LIST ${DISTIMGUI_NULL_RENDERER_SOURCES})
    target_compile_definitions(${DISTIMGUI_RUNTIME_TARGET} PRIVATE DISTIMGUI_NO_RENDERER_CAPS)
    # Selected backend (unless backend plugins are used).
    if(NOT BACKEND_PLUGIN)
        string(TOLOWER "${DISTIMGUI_FIRST_BACKEND}" _lower)
        _distimgui_backend_compile_defs("${DISTIMGUI_FIRST_BACKEND}" "${_lower}" FALSE _backend_defs)
        list(APPEND DISTIMGUI_RUNTIME_SOURCE_LIST ${DISTIMGUI_FIRST_DISPLAY} ${DISTIMGUI_FIRST_PLATFORM} ${DISTIMGUI_FIRST_RENDERER}
            ${DISTIMGUI_BACKEND_REGISTER_SOURCE} ${DISTIMGUI_SCREENSHOT_SOURCE})
        set(_source_defs "${_backend_defs};DISTIMGUI_BACKEND_ID=\"${DISTIMGUI_FIRST_BACKEND}\"")
        if(DISTIMGUI_FIRST_BACKEND_DEFS)
            list(APPEND _source_defs ${DISTIMGUI_FIRST_BACKEND_DEFS})
        endif()
        set_source_files_properties(${DISTIMGUI_FIRST_DISPLAY} ${DISTIMGUI_FIRST_PLATFORM} ${DISTIMGUI_FIRST_RENDERER}
            PROPERTIES COMPILE_DEFINITIONS "${_source_defs}")
        set_source_files_properties(${DISTIMGUI_BACKEND_REGISTER_SOURCE}
            PROPERTIES COMPILE_DEFINITIONS "${_source_defs}")
        if(DISTIMGUI_FIRST_BACKEND_LIBS)
            target_link_libraries(${DISTIMGUI_RUNTIME_TARGET} PUBLIC ${DISTIMGUI_FIRST_BACKEND_LIBS})
        endif()
    endif()
    # Optional plot libraries.
    if(INCLUDE_IMPLOT)
        list(APPEND DISTIMGUI_RUNTIME_SOURCE_LIST ${DISTIMGUI_IMPLOT_SOURCES})
        target_include_directories(${DISTIMGUI_RUNTIME_TARGET} PUBLIC
            "$<BUILD_INTERFACE:${DISTIMGUI_IMPLOT_DIR}>"
            "$<INSTALL_INTERFACE:include/third_party/implot>")
    endif()
    if(INCLUDE_IMPLOT3D)
        list(APPEND DISTIMGUI_RUNTIME_SOURCE_LIST ${DISTIMGUI_IMPLOT3D_SOURCES})
        target_include_directories(${DISTIMGUI_RUNTIME_TARGET} PUBLIC
            "$<BUILD_INTERFACE:${DISTIMGUI_IMPLOT3D_DIR}>"
            "$<INSTALL_INTERFACE:include/third_party/implot3d>")
    endif()
    # ABI and isolated-plugin host support are merged into the single runtime.
    list(APPEND DISTIMGUI_RUNTIME_SOURCE_LIST ${DISTIMGUI_ABI_SOURCES})
    if(IPLUGIN_SUPPORT)
        list(APPEND DISTIMGUI_RUNTIME_SOURCE_LIST
            ${DISTIMGUI_LOADER_SOURCES}
            ${DISTIMGUI_WIDGET_TUNNEL_SOURCES}
            ${DISTIMGUI_HOST_SERVICES_SOURCES})
        if(WIN32)
            # The broker uses Windows named shared memory and events (include/host/distimgui_broker.h).
            list(APPEND DISTIMGUI_RUNTIME_SOURCE_LIST ${DISTIMGUI_BROKER_CLIENT_SOURCES})
            target_link_libraries(${DISTIMGUI_RUNTIME_TARGET} PUBLIC kernel32)
        endif()
    endif()
    target_sources(${DISTIMGUI_RUNTIME_TARGET} PRIVATE ${DISTIMGUI_RUNTIME_SOURCE_LIST})
    distimgui_silence_third_party_sources(${DISTIMGUI_RUNTIME_SOURCE_LIST})
endif()

# --------------------------------------------------------------------------------------------------
# Interface aliases (keep the familiar target names in every packing mode)
# --------------------------------------------------------------------------------------------------
distimgui_interface_alias(imgui_core ${DISTIMGUI_RUNTIME_TARGET})
distimgui_interface_alias(imgui_widgets ${DISTIMGUI_RUNTIME_TARGET})
distimgui_interface_alias(imgui_runtime ${DISTIMGUI_RUNTIME_TARGET})

if(NOT TARGET imgui_renderer_null)
    if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
        add_library(imgui_renderer_null STATIC ${DISTIMGUI_NULL_RENDERER_SOURCES})
        distimgui_apply_common_props(imgui_renderer_null)
        target_compile_definitions(imgui_renderer_null PRIVATE DISTIMGUI_NO_RENDERER_CAPS)
        target_link_libraries(imgui_renderer_null PUBLIC ${DISTIMGUI_RUNTIME_TARGET})
        distimgui_silence_third_party_sources(${DISTIMGUI_NULL_RENDERER_SOURCES})
        list(APPEND DISTIMGUI_INSTALL_TARGETS imgui_renderer_null)
    else()
        distimgui_interface_alias(imgui_renderer_null ${DISTIMGUI_RUNTIME_TARGET})
    endif()
endif()

# --------------------------------------------------------------------------------------------------
# Fonts
# --------------------------------------------------------------------------------------------------
if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED" OR (DISTIMGUI_PACKING STREQUAL "SINGLE_SHARED" AND FONT_PLUGIN))
    set(_font_build_dlls TRUE)
else()
    set(_font_build_dlls FALSE)
endif()

if(_font_build_dlls)
    add_library(imgui_fonts_stb SHARED ${DISTIMGUI_FONT_STB_SOURCES})
    distimgui_apply_common_props(imgui_fonts_stb)
    target_link_libraries(imgui_fonts_stb PUBLIC ${DISTIMGUI_RUNTIME_TARGET})
    distimgui_export_all(imgui_fonts_stb)
    distimgui_silence_third_party_sources(${DISTIMGUI_FONT_STB_SOURCES})
    distimgui_require_symbol(imgui_fonts_stb distimgui_font_plugin_anchor_stb)
    list(APPEND DISTIMGUI_INSTALL_TARGETS imgui_fonts_stb)
    list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS imgui_fonts_stb)

    add_library(imgui_fonts_freetype SHARED ${DISTIMGUI_FONT_FREETYPE_SOURCES})
    distimgui_apply_common_props(imgui_fonts_freetype)
    target_include_directories(imgui_fonts_freetype PRIVATE "${DISTIMGUI_IMGUI_DIR}/misc/freetype")
    target_link_libraries(imgui_fonts_freetype PUBLIC ${DISTIMGUI_RUNTIME_TARGET} Freetype::Freetype)
    distimgui_export_all(imgui_fonts_freetype)
    distimgui_silence_third_party_sources(${DISTIMGUI_FONT_FREETYPE_SOURCES})
    distimgui_require_symbol(imgui_fonts_freetype distimgui_font_plugin_anchor_freetype)
    list(APPEND DISTIMGUI_INSTALL_TARGETS imgui_fonts_freetype)
    list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS imgui_fonts_freetype)
else()
    distimgui_interface_alias(imgui_fonts_stb ${DISTIMGUI_RUNTIME_TARGET})
    distimgui_interface_alias(imgui_fonts_freetype ${DISTIMGUI_RUNTIME_TARGET})
endif()

# --------------------------------------------------------------------------------------------------
# Backends
# --------------------------------------------------------------------------------------------------
set(DISTIMGUI_BACKEND_TARGETS "")
if(BACKEND_PLUGIN)
    foreach(_id IN LISTS DISTIMGUI_BACKENDS)
        _distimgui_backend_available(${_id} _avail _display _platform _renderer _defs _libs)
        string(TOLOWER "${_id}" _lower)
        set(_target "backend_${_lower}")
        add_library(${_target} SHARED
            ${_display} ${_platform} ${_renderer} ${DISTIMGUI_BACKEND_REGISTER_SOURCE} ${DISTIMGUI_SCREENSHOT_SOURCE})
        distimgui_apply_common_props(${_target})
        _distimgui_backend_compile_defs("${_id}" "${_lower}" TRUE _backend_defs)
        set(_target_defs ${_backend_defs}
            "DISTIMGUI_BACKEND_ID=\"${_id}\""
            "DISTIMGUI_BACKEND_PLUGIN=1"
            "DISTIMGUI_BACKEND_ANCHOR=distimgui_backend_anchor_${_lower}")
        if(_defs)
            list(APPEND _target_defs ${_defs})
        endif()
        target_compile_definitions(${_target} PRIVATE ${_target_defs})
        target_link_libraries(${_target} PUBLIC ${DISTIMGUI_RUNTIME_TARGET} ${_libs})
        target_include_directories(${_target} PUBLIC
            "$<BUILD_INTERFACE:${DISTIMGUI_IMGUI_DIR}>")
        set_target_properties(${_target} PROPERTIES OUTPUT_NAME "backend${_lower}")
        distimgui_export_all(${_target})
        distimgui_silence_third_party_sources(${_display} ${_platform} ${_renderer})
        distimgui_require_symbol(${_target} distimgui_backend_anchor_${_lower})
        list(APPEND DISTIMGUI_BACKEND_TARGETS ${_target})
        list(APPEND DISTIMGUI_INSTALL_TARGETS ${_target})
        list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS ${_target})
    endforeach()
else()
    string(TOLOWER "${DISTIMGUI_FIRST_BACKEND}" _lower)
    if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
        # V4-style separate platform, renderer and display shared modules.
        set(_platform_target "")
        set(_renderer_target "")
        if(DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL3_GLFW" OR DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL2_GLFW" OR
           DISTIMGUI_FIRST_BACKEND STREQUAL "VULKAN_GLFW")
            set(_platform_target imgui_platform_glfw)
            # platform module
            if(NOT TARGET ${_platform_target})
                set(_p_sources "${PROJECT_SOURCE_DIR}/modules/imgui_platform_glfw/platform_glfw.cpp" "${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_glfw.cpp")
                add_library(${_platform_target} SHARED ${_p_sources})
                distimgui_apply_common_props(${_platform_target})
                target_link_libraries(${_platform_target} PUBLIC ${DISTIMGUI_RUNTIME_TARGET} glfw)
                if(DISTIMGUI_FIRST_BACKEND STREQUAL "VULKAN_GLFW")
                    target_compile_definitions(${_platform_target} PRIVATE DISTIMGUI_HAVE_VULKAN)
                    target_link_libraries(${_platform_target} PUBLIC Vulkan::Vulkan)
                elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL2_GLFW")
                    target_compile_definitions(${_platform_target} PRIVATE DISTIMGUI_GL_LEGACY)
                endif()
                distimgui_export_all(${_platform_target})
                distimgui_silence_third_party_sources(${_p_sources})
                list(APPEND DISTIMGUI_INSTALL_TARGETS ${_platform_target})
                list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS ${_platform_target})
            endif()
        elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "DX11_WIN32" OR DISTIMGUI_FIRST_BACKEND STREQUAL "DX12_WIN32" OR
               DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL3_WIN32")
            set(_platform_target imgui_platform_win32)
            if(NOT TARGET ${_platform_target})
                set(_p_sources "${PROJECT_SOURCE_DIR}/modules/imgui_platform_win32/platform_win32.cpp" "${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_win32.cpp")
                add_library(${_platform_target} SHARED ${_p_sources})
                distimgui_apply_common_props(${_platform_target})
                target_link_libraries(${_platform_target} PUBLIC ${DISTIMGUI_RUNTIME_TARGET} dwmapi)
                distimgui_export_all(${_platform_target})
                distimgui_silence_third_party_sources(${_p_sources})
                list(APPEND DISTIMGUI_INSTALL_TARGETS ${_platform_target})
                list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS ${_platform_target})
            endif()
        endif()
        if(DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL3_GLFW" OR DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL3_WIN32")
            set(_renderer_target imgui_renderer_gl3)
        elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL2_GLFW")
            set(_renderer_target imgui_renderer_gl2)
        elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "VULKAN_GLFW")
            set(_renderer_target imgui_renderer_vulkan)
        elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "DX11_WIN32")
            set(_renderer_target imgui_renderer_dx11)
        elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "DX12_WIN32")
            set(_renderer_target imgui_renderer_dx12)
        endif()
        if(NOT TARGET ${_renderer_target})
            if(DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL3_GLFW" OR DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL3_WIN32")
                set(_r_sources "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_gl3/renderer_gl3.cpp" "${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_opengl3.cpp")
                set(_r_libs "OpenGL::GL")
            elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "OPENGL2_GLFW")
                set(_r_sources "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_gl2/renderer_gl2.cpp" "${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_opengl2.cpp")
                set(_r_libs "OpenGL::GL")
            elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "VULKAN_GLFW")
                set(_r_sources "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_vulkan/renderer_vulkan.cpp" "${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_vulkan.cpp")
                set(_r_libs "Vulkan::Vulkan")
            elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "DX11_WIN32")
                set(_r_sources "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_dx11/renderer_dx11.cpp" "${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_dx11.cpp")
                set(_r_libs "d3d11;dxgi;d3dcompiler")
            elseif(DISTIMGUI_FIRST_BACKEND STREQUAL "DX12_WIN32")
                set(_r_sources "${PROJECT_SOURCE_DIR}/modules/imgui_renderer_dx12/renderer_dx12.cpp" "${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_dx12.cpp")
                set(_r_libs "d3d12;dxgi;d3dcompiler")
            endif()
            add_library(${_renderer_target} SHARED ${_r_sources})
            distimgui_apply_common_props(${_renderer_target})
            target_compile_definitions(${_renderer_target} PRIVATE DISTIMGUI_NO_RENDERER_CAPS)
            target_link_libraries(${_renderer_target} PUBLIC ${DISTIMGUI_RUNTIME_TARGET} ${_r_libs})
            distimgui_export_all(${_renderer_target})
            distimgui_silence_third_party_sources(${_r_sources})
            list(APPEND DISTIMGUI_INSTALL_TARGETS ${_renderer_target})
            list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS ${_renderer_target})
        endif()
        # display module: renamed display entry points + registration shim
        set(_display_target "imgui_display_${_lower}")
        add_library(${_display_target} SHARED ${DISTIMGUI_FIRST_DISPLAY} ${DISTIMGUI_BACKEND_REGISTER_SOURCE} ${DISTIMGUI_SCREENSHOT_SOURCE})
        distimgui_apply_common_props(${_display_target})
        _distimgui_backend_compile_defs("${DISTIMGUI_FIRST_BACKEND}" "${_lower}" FALSE _backend_defs)
        target_compile_definitions(${_display_target} PRIVATE ${_backend_defs}
            "DISTIMGUI_BACKEND_PLUGIN=1"
            "DISTIMGUI_BACKEND_ID=\"${DISTIMGUI_FIRST_BACKEND}\""
            "DISTIMGUI_BACKEND_ANCHOR=distimgui_backend_anchor_${_lower}")
        target_link_libraries(${_display_target} PUBLIC ${DISTIMGUI_RUNTIME_TARGET} ${_platform_target} ${_renderer_target})
        distimgui_export_all(${_display_target})
        distimgui_silence_third_party_sources(${DISTIMGUI_FIRST_DISPLAY})
        distimgui_require_symbol(${_display_target} distimgui_backend_anchor_${_lower})
        list(APPEND DISTIMGUI_BACKEND_TARGETS ${_display_target})
        list(APPEND DISTIMGUI_INSTALL_TARGETS ${_display_target})
        list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS ${_display_target})
    else()
        distimgui_interface_alias(imgui_display_${_lower} ${DISTIMGUI_RUNTIME_TARGET})
        set(DISTIMGUI_BACKEND_TARGETS imgui_display_${_lower})
    endif()
endif()

# --------------------------------------------------------------------------------------------------
# ImPlot / ImPlot3D
# --------------------------------------------------------------------------------------------------
if(INCLUDE_IMPLOT)
    if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
        add_library(implot SHARED ${DISTIMGUI_IMPLOT_SOURCES})
        distimgui_apply_common_props(implot)
        target_include_directories(implot PUBLIC
            "$<BUILD_INTERFACE:${DISTIMGUI_IMPLOT_DIR}>"
            "$<INSTALL_INTERFACE:include/third_party/implot>")
        target_link_libraries(implot PUBLIC ${DISTIMGUI_RUNTIME_TARGET})
        distimgui_export_all(implot)
        distimgui_silence_third_party_sources(${DISTIMGUI_IMPLOT_SOURCES})
        list(APPEND DISTIMGUI_INSTALL_TARGETS implot)
        list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS implot)
    else()
        distimgui_interface_alias(implot ${DISTIMGUI_RUNTIME_TARGET})
    endif()
endif()
if(INCLUDE_IMPLOT3D)
    if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
        add_library(implot3d SHARED ${DISTIMGUI_IMPLOT3D_SOURCES})
        distimgui_apply_common_props(implot3d)
        target_include_directories(implot3d PUBLIC
            "$<BUILD_INTERFACE:${DISTIMGUI_IMPLOT3D_DIR}>"
            "$<INSTALL_INTERFACE:include/third_party/implot3d>")
        target_link_libraries(implot3d PUBLIC ${DISTIMGUI_RUNTIME_TARGET})
        distimgui_export_all(implot3d)
        distimgui_silence_third_party_sources(${DISTIMGUI_IMPLOT3D_SOURCES})
        list(APPEND DISTIMGUI_INSTALL_TARGETS implot3d)
        list(APPEND DISTIMGUI_RUNTIME_SHARED_TARGETS implot3d)
    else()
        distimgui_interface_alias(implot3d ${DISTIMGUI_RUNTIME_TARGET})
    endif()
endif()

# --------------------------------------------------------------------------------------------------
# Demo (compiled into the runtime; alias keeps the familiar target name)
# --------------------------------------------------------------------------------------------------
distimgui_interface_alias(imgui_demo ${DISTIMGUI_RUNTIME_TARGET})

# --------------------------------------------------------------------------------------------------
# Isolated-plugin host support
# --------------------------------------------------------------------------------------------------
if(IPLUGIN_SUPPORT)
    if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
        add_library(dist_imgui_loader STATIC ${DISTIMGUI_LOADER_SOURCES})
        distimgui_apply_common_props(dist_imgui_loader)
        target_link_libraries(dist_imgui_loader PRIVATE dist_imgui_abi)
        if(WIN32)
            target_link_libraries(dist_imgui_loader PRIVATE kernel32)
        endif()
        add_library(dist_imgui_widget_tunnel STATIC ${DISTIMGUI_WIDGET_TUNNEL_SOURCES})
        distimgui_apply_common_props(dist_imgui_widget_tunnel)
        add_library(dist_imgui_host_services STATIC ${DISTIMGUI_HOST_SERVICES_SOURCES})
        distimgui_apply_common_props(dist_imgui_host_services)
        target_link_libraries(dist_imgui_host_services PUBLIC ${DISTIMGUI_RUNTIME_TARGET} dist_imgui_loader dist_imgui_widget_tunnel dist_imgui_abi)
        if(WIN32)
            add_library(dist_imgui_broker_client STATIC ${DISTIMGUI_BROKER_CLIENT_SOURCES})
            distimgui_apply_common_props(dist_imgui_broker_client)
            target_link_libraries(dist_imgui_broker_client PUBLIC dist_imgui_host_services dist_imgui_widget_tunnel dist_imgui_abi)
            list(APPEND DISTIMGUI_INSTALL_TARGETS dist_imgui_broker_client)
        endif()
        list(APPEND DISTIMGUI_INSTALL_TARGETS
            dist_imgui_loader dist_imgui_widget_tunnel dist_imgui_host_services)
    else()
        distimgui_interface_alias(dist_imgui_loader ${DISTIMGUI_RUNTIME_TARGET})
        distimgui_interface_alias(dist_imgui_widget_tunnel ${DISTIMGUI_RUNTIME_TARGET})
        distimgui_interface_alias(dist_imgui_host_services ${DISTIMGUI_RUNTIME_TARGET})
        if(WIN32)
            distimgui_interface_alias(dist_imgui_broker_client ${DISTIMGUI_RUNTIME_TARGET})
        endif()
        distimgui_interface_alias(dist_imgui_abi ${DISTIMGUI_RUNTIME_TARGET})
    endif()

    if(WIN32)
        add_executable(distimgui_broker ${DISTIMGUI_BROKER_SOURCES})
        distimgui_apply_common_props(distimgui_broker)
        if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
            target_link_libraries(distimgui_broker PRIVATE dist_imgui_loader dist_imgui_widget_tunnel dist_imgui_abi)
        else()
            target_link_libraries(distimgui_broker PRIVATE ${DISTIMGUI_RUNTIME_TARGET})
        endif()
        target_link_libraries(distimgui_broker PRIVATE kernel32)
    endif()

    # Generated widget tunnel table (optional, used by tunnel tests).
    set(DISTIMGUI_TUNNEL_DIR "${CMAKE_BINARY_DIR}/tunnel")
    set(_tunnel_source "${DISTIMGUI_TUNNEL_DIR}/distimgui_tunnel_imgui.cpp")
    set(DISTIMGUI_TUNNEL_COVERAGE "${DISTIMGUI_TUNNEL_DIR}/tunnel_coverage.txt")
    add_custom_command(
        OUTPUT "${_tunnel_source}" "${DISTIMGUI_TUNNEL_COVERAGE}"
        COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/gen_tunnel.py"
                --clang-lib "${DISTIMGUI_LIBCLANG}"
                --out "${DISTIMGUI_TUNNEL_DIR}"
                --vendor "${DISTIMGUI_IMGUI_DIR}"
                --imconfig-dir "${DISTIMGUI_GENERATED_DIR}"
        DEPENDS "${PROJECT_SOURCE_DIR}/tools/gen_tunnel.py" "${DISTIMGUI_IMGUI_DIR}/imgui.h" "${_imconfig_header}"
        COMMENT "distimgui: generating the widget tunnel table"
        VERBATIM)
    add_custom_target(distimgui_tunnel_table DEPENDS "${_tunnel_source}")
    add_library(imgui_widgets_tunnel STATIC "${_tunnel_source}")
    distimgui_apply_common_props(imgui_widgets_tunnel)
    add_dependencies(imgui_widgets_tunnel distimgui_tunnel_table)
    target_link_libraries(imgui_widgets_tunnel PUBLIC imgui_widgets dist_imgui_widget_tunnel)
else()
    # ABI is still needed when plugin support is off; expose it through the runtime in single modes.
    if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
        # dist_imgui_abi already created above
    else()
        distimgui_interface_alias(dist_imgui_abi ${DISTIMGUI_RUNTIME_TARGET})
    endif()
endif()

# --------------------------------------------------------------------------------------------------
# In-tree namespace aliases (same names as the installed DistImgui:: package targets)
# --------------------------------------------------------------------------------------------------
function(distimgui_namespace_alias target_name alias_name)
    if(TARGET ${target_name} AND NOT TARGET ${alias_name})
        add_library(${alias_name} ALIAS ${target_name})
    endif()
endfunction()
distimgui_namespace_alias(${DISTIMGUI_RUNTIME_TARGET} DistImgui::runtime)
distimgui_namespace_alias(imgui_config DistImgui::imgui_config)
foreach(_ns_target
        imgui_config imgui_core imgui_widgets imgui_demo imgui_fonts_stb imgui_fonts_freetype imgui_renderer_null
        dist_imgui_loader dist_imgui_widget_tunnel dist_imgui_host_services dist_imgui_broker_client
        dist_imgui_abi implot implot3d)
    distimgui_namespace_alias(${_ns_target} DistImgui::${_ns_target})
endforeach()
foreach(_ns_backend IN LISTS DISTIMGUI_BACKEND_TARGETS)
    distimgui_namespace_alias(${_ns_backend} DistImgui::${_ns_backend})
endforeach()

# --------------------------------------------------------------------------------------------------
# Install / package
# --------------------------------------------------------------------------------------------------
get_property(DISTIMGUI_INTERFACE_ALIASES GLOBAL PROPERTY DISTIMGUI_INTERFACE_ALIASES)
if(DISTIMGUI_PACKING STREQUAL "SEPARATED_SHARED")
    # imgui_renderer_null / aliases are exported too
    if(TARGET imgui_renderer_null)
        list(APPEND DISTIMGUI_INSTALL_TARGETS imgui_renderer_null)
    endif()
endif()
foreach(_alias IN LISTS DISTIMGUI_INTERFACE_ALIASES)
    list(APPEND DISTIMGUI_INSTALL_TARGETS ${_alias})
endforeach()
list(REMOVE_DUPLICATES DISTIMGUI_INSTALL_TARGETS)

if(DISTIMGUI_ENABLE_INSTALL)
    install(TARGETS ${DISTIMGUI_INSTALL_TARGETS}
        EXPORT DistImguiTargets
        ARCHIVE DESTINATION lib
        RUNTIME DESTINATION bin
        LIBRARY DESTINATION lib)
    install(EXPORT DistImguiTargets NAMESPACE DistImgui:: DESTINATION lib/cmake/DistImgui)
    if(TARGET distimgui_broker)
        install(TARGETS distimgui_broker RUNTIME DESTINATION bin)
    endif()
    install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/" DESTINATION include)
    install(FILES "${_config_header}" DESTINATION include/dist)
    install(FILES "${_imconfig_header}" DESTINATION include/third_party/imgui)
    if(IPLUGIN_SUPPORT OR DISTIMGUI_BUILD_TESTS)
        install(FILES
            "${DISTIMGUI_TRUSTED_GEN_DIR}/distimgui_imgui_abi.h"
            "${DISTIMGUI_TRUSTED_GEN_DIR}/distimgui_imgui_function_table.h"
            "${DISTIMGUI_TRUSTED_GEN_DIR}/distimgui_trusted_imgui.hpp"
            DESTINATION include/host)
        install(FILES
            "${DISTIMGUI_TRUSTED_GEN_DIR}/distimgui_imgui_abi_probe.cpp"
            "${DISTIMGUI_TRUSTED_GEN_DIR}/distimgui_imgui_plugin_forwarders.cpp"
            DESTINATION share/distimgui/trusted)
    endif()
    install(DIRECTORY "${DISTIMGUI_IMGUI_DIR}/" DESTINATION include/third_party/imgui FILES_MATCHING PATTERN "*.h")
    if(INCLUDE_IMPLOT)
        install(DIRECTORY "${DISTIMGUI_IMPLOT_DIR}/" DESTINATION include/third_party/implot FILES_MATCHING PATTERN "*.h")
    endif()
    if(INCLUDE_IMPLOT3D)
        install(DIRECTORY "${DISTIMGUI_IMPLOT3D_DIR}/" DESTINATION include/third_party/implot3d FILES_MATCHING PATTERN "*.h")
    endif()
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION .)
    set(_vendor_manifest "# Third-party sources\n\n")
    string(APPEND _vendor_manifest
        "- Dear ImGui: version ${DISTIMGUI_IMGUI_VERSION}, source `${DISTIMGUI_IMGUI_DIR}`, archive sha256 `${DISTIMGUI_VENDOR_IMGUI_SHA256}`\n")
    if(INCLUDE_IMPLOT)
        string(APPEND _vendor_manifest
            "- ImPlot: source `${DISTIMGUI_IMPLOT_DIR}`, archive sha256 `${DISTIMGUI_VENDOR_IMPLOT_SHA256}`\n")
    endif()
    if(INCLUDE_IMPLOT3D)
        string(APPEND _vendor_manifest
            "- ImPlot3D: source `${DISTIMGUI_IMPLOT3D_DIR}`, archive sha256 `${DISTIMGUI_VENDOR_IMPLOT3D_SHA256}`\n")
    endif()
    string(APPEND _vendor_manifest "\n## Licenses\n\n")
    set(_vendor_dirs "imgui|${DISTIMGUI_IMGUI_DIR}")
    if(INCLUDE_IMPLOT)
        list(APPEND _vendor_dirs "implot|${DISTIMGUI_IMPLOT_DIR}")
    endif()
    if(INCLUDE_IMPLOT3D)
        list(APPEND _vendor_dirs "implot3d|${DISTIMGUI_IMPLOT3D_DIR}")
    endif()
    foreach(_entry IN LISTS _vendor_dirs)
        string(REPLACE "|" ";" _pair "${_entry}")
        list(GET _pair 0 _lib)
        list(GET _pair 1 _dir)
        if(_dir)
            foreach(_license_name LICENSE LICENSE.txt LICENSE.md)
                if(EXISTS "${_dir}/${_license_name}")
                    install(FILES "${_dir}/${_license_name}"
                        DESTINATION "include/third_party/${_lib}"
                        RENAME "${_license_name}")
                    string(APPEND _vendor_manifest "- ${_lib}: `include/third_party/${_lib}/${_license_name}`\n")
                    break()
                endif()
            endforeach()
        endif()
    endforeach()
    string(APPEND _vendor_manifest "\nThe upstream license texts are installed next to the headers.\n")
    file(WRITE "${DISTIMGUI_GENERATED_DIR}/VENDOR.md" "${_vendor_manifest}")
    install(FILES "${DISTIMGUI_GENERATED_DIR}/VENDOR.md" DESTINATION include/third_party)

    include(CMakePackageConfigHelpers)
    set(DISTIMGUI_PACKAGE_NEEDS_GLFW ${DISTIMGUI_PACKAGE_NEEDS_GLFW})
    set(DISTIMGUI_PACKAGE_NEEDS_OPENGL ${DISTIMGUI_PACKAGE_NEEDS_OPENGL})
    set(DISTIMGUI_PACKAGE_NEEDS_FREETYPE ${DISTIMGUI_PACKAGE_NEEDS_FREETYPE})
    set(DISTIMGUI_PACKAGE_NEEDS_VULKAN ${DISTIMGUI_PACKAGE_NEEDS_VULKAN})
    set(DISTIMGUI_PACKAGE_PACKING "${DISTIMGUI_PACKING}")
    set(DISTIMGUI_PACKAGE_IPLUGIN_SUPPORT ${IPLUGIN_SUPPORT_VALUE})
    set(DISTIMGUI_PACKAGE_BACKEND_PLUGIN ${BACKEND_PLUGIN_VALUE})
    set(DISTIMGUI_PACKAGE_FONT_PLUGIN ${FONT_PLUGIN_VALUE})
    set(DISTIMGUI_PACKAGE_INCLUDE_IMPLOT ${INCLUDE_IMPLOT_VALUE})
    set(DISTIMGUI_PACKAGE_INCLUDE_IMPLOT3D ${INCLUDE_IMPLOT3D_VALUE})
    set(DISTIMGUI_PACKAGE_CXX_STANDARD ${DISTIMGUI_CXX_STANDARD})
    set(DISTIMGUI_PACKAGE_ABI_HASH "${DISTIMGUI_ABI_HASH}")
    set(DISTIMGUI_PACKAGE_IMCONFIG "${_imconfig_summary}")
    set(DISTIMGUI_PACKAGE_IMCONFIG_HEADER "${_imconfig_header}")
    set(DISTIMGUI_PACKAGE_CXX_COMPILER_ID "${CMAKE_CXX_COMPILER_ID}")
    set(DISTIMGUI_PACKAGE_CXX_COMPILER_VERSION "${CMAKE_CXX_COMPILER_VERSION}")
    set(DISTIMGUI_PACKAGE_BACKENDS "${DISTIMGUI_BACKENDS}")
    configure_package_config_file(
        "${PROJECT_SOURCE_DIR}/cmake/DistImguiConfig.cmake.in"
        "${CMAKE_BINARY_DIR}/DistImguiConfig.cmake"
        INSTALL_DESTINATION lib/cmake/DistImgui)
    write_basic_package_version_file(
        "${CMAKE_BINARY_DIR}/DistImguiConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
        ARCH_INDEPENDENT)
    install(FILES
        "${CMAKE_BINARY_DIR}/DistImguiConfig.cmake"
        "${CMAKE_BINARY_DIR}/DistImguiConfigVersion.cmake"
        DESTINATION lib/cmake/DistImgui)
endif()

# --------------------------------------------------------------------------------------------------
# Tests and example
# --------------------------------------------------------------------------------------------------
if(DISTIMGUI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(EXAMPLE)
    add_subdirectory(example/simple)
endif()
if(DISTIMGUI_ENABLE_INSTALL)
    distimgui_install_runtime_dependencies(bin)
endif()

message(STATUS "distimgui: packing=${DISTIMGUI_PACKING}, backends=${DISTIMGUI_BACKENDS}, implot=${INCLUDE_IMPLOT}, implot3d=${INCLUDE_IMPLOT3D}, backend_plugin=${BACKEND_PLUGIN}, font_plugin=${FONT_PLUGIN}, iplugin_support=${IPLUGIN_SUPPORT}, example=${EXAMPLE}")
message(STATUS "distimgui: ABI hash ${DISTIMGUI_ABI_HASH} (Dear ImGui ${DISTIMGUI_IMGUI_VERSION})")
