cmake_minimum_required(VERSION 3.20)

# Trusted Dear ImGui plugin example (ADR 0023): a host application that loads the standard Dear
# ImGui demo window from an isolated trusted plugin (DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI).
#
# In-tree (root CMakeLists.txt with EXAMPLE=ON and IPLUGIN_SUPPORT=ON): links the DistImgui targets
# and generated trusted sources of the parent project.
# Standalone: uses an installed DistImgui package when found; otherwise fetches the pinned project
# from GitHub (or uses the enclosing source tree when configured inside a checkout). The default
# install prefix is <repo>/exec/<Debug|Release>/bin.

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(distimgui_example_trusted_iplugin LANGUAGES C CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_C_STANDARD 99)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)

    if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
        if(CMAKE_BUILD_TYPE)
            set(_distimgui_type "${CMAKE_BUILD_TYPE}")
        else()
            set(_distimgui_type "Debug")
        endif()
        get_filename_component(_distimgui_repo_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
        set(CMAKE_INSTALL_PREFIX "${_distimgui_repo_root}/exec/${_distimgui_type}" CACHE PATH "Install prefix" FORCE)
    endif()
    set(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT FALSE)

    include(FetchContent)
    find_package(DistImgui CONFIG QUIET)
    if(TARGET DistImgui::runtime)
        set(_distimgui_installed TRUE)
        set(_distimgui_root "${DistImgui_PREFIX}")
    else()
        set(_distimgui_installed FALSE)
        set(DISTIMGUI_GIT_REPOSITORY "https://github.com/Murlokotom/distimgui.git" CACHE STRING "distimgui repository URL")
        set(DISTIMGUI_GIT_TAG "main" CACHE STRING "distimgui git revision")
        if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_DISTIMGUI AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../include/dist/distimgui_module.h")
            # Inside a distimgui checkout: use the enclosing source tree as the FetchContent source.
            set(FETCHCONTENT_SOURCE_DIR_DISTIMGUI "${CMAKE_CURRENT_SOURCE_DIR}/../..")
        endif()
        if(WIN32)
            set(_trusted_default_backends "OPENGL3_GLFW;DX11_WIN32")
        else()
            set(_trusted_default_backends "OPENGL3_GLFW")
        endif()
        set(SINGLE_SHARED OFF CACHE BOOL "" FORCE)
        set(SINGLE_STATIC OFF CACHE BOOL "" FORCE)
        set(SEPARATED_SHARED ON CACHE BOOL "" FORCE)
        set(BACKEND "${_trusted_default_backends}" CACHE STRING "" FORCE)
        set(BACKEND_PLUGIN ON CACHE BOOL "" FORCE)
        set(FONT_PLUGIN OFF CACHE BOOL "" FORCE)
        set(IPLUGIN_SUPPORT ON CACHE BOOL "" FORCE)
        set(EXAMPLE OFF CACHE BOOL "" FORCE)
        set(DISTIMGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(DISTIMGUI_ENABLE_INSTALL ON CACHE BOOL "" FORCE)
        FetchContent_Declare(DistImgui
            GIT_REPOSITORY "${DISTIMGUI_GIT_REPOSITORY}"
            GIT_TAG "${DISTIMGUI_GIT_TAG}")
        FetchContent_MakeAvailable(DistImgui)
        set(_distimgui_root "${distimgui_SOURCE_DIR}")
    endif()
    if(EXISTS "${_distimgui_root}/cmake/DistImguiRuntimeDeps.cmake")
        include("${_distimgui_root}/cmake/DistImguiRuntimeDeps.cmake")
    endif()
    set(_distimgui_standalone TRUE)
else()
    set(_distimgui_standalone FALSE)
    set(_distimgui_installed FALSE)
    set(_distimgui_root "${PROJECT_SOURCE_DIR}")
endif()

if((DEFINED DistImgui_IPLUGIN_SUPPORT AND NOT DistImgui_IPLUGIN_SUPPORT) OR
   (DEFINED IPLUGIN_SUPPORT AND NOT IPLUGIN_SUPPORT))
    message(FATAL_ERROR "trusted_iplugin example requires DistImgui with IPLUGIN_SUPPORT=ON")
endif()

# Locate the pre-generated trusted Dear ImGui table/probe and the exact Dear ImGui headers.
if(DEFINED DistImgui_TRUSTED_IMGUI_FORWARDERS AND DEFINED DistImgui_TRUSTED_IMGUI_ABI_PROBE)
    set(_trusted_forwarders "${DistImgui_TRUSTED_IMGUI_FORWARDERS}")
    set(_trusted_abi_probe "${DistImgui_TRUSTED_IMGUI_ABI_PROBE}")
    set(_trusted_include_dirs
        "${DistImgui_INCLUDE_DIR}"
        "${DistImgui_INCLUDE_DIR}/third_party/imgui")
else()
    if(DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS)
        set(_trusted_variant "debug-off")
    else()
        set(_trusted_variant "debug-on")
    endif()
    if(DEFINED DISTIMGUI_GENERATED_SOURCE_DIR)
        set(_trusted_generated_source_dir "${DISTIMGUI_GENERATED_SOURCE_DIR}")
    else()
        set(_trusted_generated_source_dir "${_distimgui_root}/generated/${_trusted_variant}")
    endif()
    set(_trusted_generated_dir "${_trusted_generated_source_dir}/host")
    set(_trusted_forwarders "${_trusted_generated_dir}/distimgui_imgui_plugin_forwarders.cpp")
    set(_trusted_abi_probe "${_trusted_generated_dir}/distimgui_imgui_abi_probe.cpp")
    if(DEFINED DISTIMGUI_GENERATED_DIR)
        set(_distimgui_generated_dir "${DISTIMGUI_GENERATED_DIR}")
    else()
        # distimgui generates its helper imconfig/config headers in <top build>/generated.
        set(_distimgui_generated_dir "${CMAKE_BINARY_DIR}/generated")
    endif()
    if(DEFINED DISTIMGUI_IMGUI_DIR)
        set(_trusted_imgui_dir "${DISTIMGUI_IMGUI_DIR}")
    else()
        set(_trusted_imgui_dir "${_distimgui_root}/include/third_party/imgui")
    endif()
    set(_trusted_include_dirs
        "${_distimgui_root}/include"
        "${_distimgui_generated_dir}"
        "${_trusted_generated_source_dir}"
        "${_trusted_imgui_dir}")
endif()
if(NOT EXISTS "${_trusted_forwarders}" OR NOT EXISTS "${_trusted_abi_probe}")
    message(FATAL_ERROR
        "trusted_iplugin example: trusted generated sources not found: ${_trusted_forwarders} / ${_trusted_abi_probe}")
endif()

add_library(distimgui_demo_iplugin SHARED
    demo_plugin.cpp
    "${_trusted_forwarders}"
    "${_trusted_abi_probe}")
target_include_directories(distimgui_demo_iplugin PRIVATE ${_trusted_include_dirs})
target_compile_definitions(distimgui_demo_iplugin PRIVATE
    IMGUI_DEFINE_MATH_OPERATORS
    "IMGUI_USER_CONFIG=\"distimgui_imconfig.h\"")
set_target_properties(distimgui_demo_iplugin PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
    OUTPUT_NAME distimgui_demo_iplugin)
target_compile_options(distimgui_demo_iplugin PRIVATE -Wall -Wextra -Wpedantic)
if(WIN32)
    # Embed the GCC runtime (libgcc, libstdc++, winpthread) in the plugin DLL so the trusted plugin
    # has no MinGW runtime DLL dependencies; only system DLLs remain.
    target_link_options(distimgui_demo_iplugin PRIVATE
        -static
        -Wl,--no-undefined
        -Wl,--exclude-libs,ALL
        -Wl,--enable-runtime-pseudo-reloc)
else()
    target_link_options(distimgui_demo_iplugin PRIVATE -Wl,-z,defs)
endif()

add_executable(trusted_iplugin main.cpp)
target_compile_options(trusted_iplugin PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(trusted_iplugin PRIVATE
    DistImgui::runtime
    DistImgui::imgui_fonts_stb
    DistImgui::imgui_fonts_freetype)
foreach(_dep IN ITEMS
        DistImgui::dist_imgui_loader
        DistImgui::dist_imgui_host_services
        DistImgui::dist_imgui_widget_tunnel
        DistImgui::dist_imgui_abi)
    if(TARGET ${_dep})
        target_link_libraries(trusted_iplugin PRIVATE ${_dep})
    endif()
endforeach()
set(_trusted_backend_targets "")
if(DEFINED DISTIMGUI_BACKEND_TARGETS AND DISTIMGUI_BACKEND_TARGETS)
    set(_trusted_backend_targets ${DISTIMGUI_BACKEND_TARGETS})
else()
    set(_trusted_backend_names "")
    if(DEFINED DistImgui_BACKENDS AND DistImgui_BACKENDS)
        set(_trusted_backend_names ${DistImgui_BACKENDS})
    elseif(DEFINED BACKEND AND BACKEND)
        set(_trusted_backend_names ${BACKEND})
    endif()
    foreach(_backend IN LISTS _trusted_backend_names)
        string(TOLOWER "${_backend}" _lower)
        if(TARGET DistImgui::backend_${_lower})
            list(APPEND _trusted_backend_targets DistImgui::backend_${_lower})
        elseif(TARGET DistImgui::imgui_display_${_lower})
            list(APPEND _trusted_backend_targets DistImgui::imgui_display_${_lower})
        endif()
    endforeach()
endif()
if(_trusted_backend_targets)
    target_link_libraries(trusted_iplugin PRIVATE ${_trusted_backend_targets})
endif()
add_dependencies(trusted_iplugin distimgui_demo_iplugin)

function(_trusted_copy_if_shared target dependency)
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
        distimgui_demo_iplugin)
    _trusted_copy_if_shared(trusted_iplugin ${_dep})
endforeach()
foreach(_backend IN LISTS _trusted_backend_targets)
    _trusted_copy_if_shared(trusted_iplugin ${_backend})
endforeach()

if(UNIX)
    set_target_properties(trusted_iplugin PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
endif()
if(_distimgui_standalone OR DISTIMGUI_ENABLE_INSTALL)
    install(TARGETS trusted_iplugin distimgui_demo_iplugin
        RUNTIME DESTINATION bin
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib)
endif()

if(_distimgui_standalone)
    enable_testing()
    add_test(NAME example_trusted_iplugin_smoke COMMAND trusted_iplugin --smoke)
    if(COMMAND distimgui_install_runtime_dependencies)
        distimgui_install_runtime_dependencies(bin)
    endif()
elseif(DISTIMGUI_BUILD_TESTS)
    add_test(NAME example_trusted_iplugin_smoke COMMAND trusted_iplugin --smoke)
endif()
