cmake_minimum_required(VERSION 3.20)

# Standalone or in-tree build of the simple demo application.
#
# In-tree (root CMakeLists.txt, EXAMPLE=ON): links the DistImgui targets of the parent project.
# Standalone: fetches distimgui via FetchContent and installs the demo plus its runtime DLLs into
# <repo>/exec/<Debug|Release>/bin by default.

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(distimgui_example_simple LANGUAGES C CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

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

    # Use an installed DistImgui package when present; otherwise fetch the pinned project from
    # GitHub (or use the enclosing source tree when this example is built from a checkout).
    include(FetchContent)
    find_package(DistImgui CONFIG QUIET)
    if(NOT TARGET DistImgui::runtime)
        set(DISTIMGUI_GIT_REPOSITORY "https://github.com/Murlokotom/distimgui.git" CACHE STRING "distimgui repository URL")
        set(DISTIMGUI_GIT_TAG "main" CACHE STRING "distimgui git revision")
        if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_DISTIMGUI AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../include/dist/distimgui_module.h")
            # Inside a distimgui checkout: use the enclosing source tree as the FetchContent source.
            set(FETCHCONTENT_SOURCE_DIR_DISTIMGUI "${CMAKE_CURRENT_SOURCE_DIR}/../..")
        endif()
        set(EXAMPLE OFF CACHE BOOL "" FORCE)
        set(DISTIMGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(DistImgui
            GIT_REPOSITORY "${DISTIMGUI_GIT_REPOSITORY}"
            GIT_TAG "${DISTIMGUI_GIT_TAG}")
        FetchContent_MakeAvailable(DistImgui)
    endif()
    if(DEFINED distimgui_SOURCE_DIR)
        set(_distimgui_root "${distimgui_SOURCE_DIR}")
    else()
        set(_distimgui_root "${DistImgui_PREFIX}")
    endif()
    if(EXISTS "${_distimgui_root}/cmake/DistImguiRuntimeDeps.cmake")
        include("${_distimgui_root}/cmake/DistImguiRuntimeDeps.cmake")
    endif()
    set(_distimgui_standalone TRUE)
else()
    set(_distimgui_standalone FALSE)
endif()

add_executable(distimgui_demo main.cpp)
target_compile_options(distimgui_demo PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(distimgui_demo PRIVATE
    DistImgui::runtime
    DistImgui::imgui_fonts_stb
    DistImgui::imgui_fonts_freetype)
foreach(_dep IN ITEMS
        DistImgui::dist_imgui_loader
        DistImgui::dist_imgui_host_services
        DistImgui::dist_imgui_widget_tunnel
        DistImgui::dist_imgui_abi)
    if(TARGET ${_dep})
        target_link_libraries(distimgui_demo PRIVATE ${_dep})
    endif()
endforeach()
if(DEFINED DISTIMGUI_BACKEND_TARGETS AND DISTIMGUI_BACKEND_TARGETS)
    target_link_libraries(distimgui_demo PRIVATE ${DISTIMGUI_BACKEND_TARGETS})
elseif(DEFINED DistImgui_BACKENDS)
    foreach(_backend IN LISTS DistImgui_BACKENDS)
        string(TOLOWER "${_backend}" _lower)
        if(TARGET DistImgui::backend_${_lower})
            target_link_libraries(distimgui_demo PRIVATE DistImgui::backend_${_lower})
        elseif(TARGET DistImgui::imgui_display_${_lower})
            target_link_libraries(distimgui_demo PRIVATE DistImgui::imgui_display_${_lower})
        endif()
    endforeach()
endif()
if(TARGET DistImgui::implot)
    target_link_libraries(distimgui_demo PRIVATE DistImgui::implot)
    target_compile_definitions(distimgui_demo PRIVATE DISTIMGUI_DEMO_HAVE_IMPLOT=1)
endif()
if(TARGET DistImgui::implot3d)
    target_link_libraries(distimgui_demo PRIVATE DistImgui::implot3d)
    target_compile_definitions(distimgui_demo PRIVATE DISTIMGUI_DEMO_HAVE_IMPLOT3D=1)
endif()

function(_distimgui_simple_copy_dlls target)
    set(_deps
        DistImgui::runtime
        DistImgui::imgui_fonts_stb
        DistImgui::imgui_fonts_freetype
        DistImgui::implot
        DistImgui::implot3d
        ${DISTIMGUI_BACKEND_TARGETS})
    if(DEFINED DistImgui_BACKENDS)
        foreach(_backend IN LISTS DistImgui_BACKENDS)
            string(TOLOWER "${_backend}" _lower)
            list(APPEND _deps DistImgui::backend_${_lower} DistImgui::imgui_display_${_lower})
        endforeach()
    endif()
    foreach(_dep IN LISTS _deps)
        if(TARGET ${_dep})
            get_target_property(_dep_type ${_dep} TYPE)
            if(_dep_type STREQUAL "SHARED_LIBRARY")
                add_custom_command(TARGET ${target} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${_dep}>" "$<TARGET_FILE_DIR:${target}>"
                    VERBATIM)
            endif()
        endif()
    endforeach()
endfunction()
_distimgui_simple_copy_dlls(distimgui_demo)

if(_distimgui_standalone OR DISTIMGUI_ENABLE_INSTALL)
    install(TARGETS distimgui_demo RUNTIME DESTINATION bin)
endif()

if(_distimgui_standalone)
    enable_testing()
    add_test(NAME example_smoke COMMAND distimgui_demo)
    set_tests_properties(example_smoke PROPERTIES ENVIRONMENT "DISTIMGUI_DEMO_SMOKE=1")
    if(COMMAND distimgui_install_runtime_dependencies)
        distimgui_install_runtime_dependencies(bin)
    endif()
elseif(DISTIMGUI_BUILD_TESTS)
    add_test(NAME example_smoke COMMAND distimgui_demo)
    set_tests_properties(example_smoke PROPERTIES ENVIRONMENT "DISTIMGUI_DEMO_SMOKE=1")
endif()
