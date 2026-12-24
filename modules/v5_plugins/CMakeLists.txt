# V5 packaging: every peripheral module as a plugin, all built in one directory so the runtime
# import library (produced by the executable link) has a build rule visible to the consumers.
#
# The sources live in the module directories; this file only re-declares the targets with
# TYPE=SHARED and the runtime import dependency instead of a static imgui_core.

add_custom_command(OUTPUT "${DISTIMGUI_V5_IMPORT_LIB}"
    COMMAND ${CMAKE_COMMAND} -E touch "${DISTIMGUI_V5_IMPORT_LIB}"
    DEPENDS dist_imgui_test_host_stb
    COMMENT "distimgui: V5 runtime import library"
    VERBATIM)

set(DISTIMGUI_V5_DEPS dist_imgui_test_host_stb)

function(distimgui_v5_plugin target name)
    cmake_parse_arguments(P "" "" "SOURCES;INCLUDE_DIRS" ${ARGN})
    add_library(${target} SHARED ${P_SOURCES})
    add_dependencies(${target} dist_imgui_test_host_stb)
    target_include_directories(${target}
        PUBLIC "${PROJECT_SOURCE_DIR}/include"
        SYSTEM PUBLIC "${DISTIMGUI_VENDOR_DIR}")
    if(P_INCLUDE_DIRS)
        target_include_directories(${target} SYSTEM PUBLIC ${P_INCLUDE_DIRS})
    endif()
    target_compile_features(${target} PUBLIC cxx_std_11)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(${target} PRIVATE IMGUI_DEFINE_MATH_OPERATORS)
    # The runtime symbols come from the executable's import library. It is linked as a plain file:
    # the V5 bootstrap (tools/build_v5.cmake) links the executable first, so the file exists when
    # this configuration is generated.
    target_link_libraries(${target} PRIVATE dist_imgui_abi "${DISTIMGUI_V5_IMPORT_LIB}")
    target_link_options(${target} PRIVATE
        -Wl,--export-all-symbols
        -Wl,--enable-runtime-pseudo-reloc)
    foreach(_source IN LISTS P_SOURCES)
        if(_source MATCHES "third_party")
            set_source_files_properties("${_source}" PROPERTIES COMPILE_OPTIONS "-w")
        endif()
    endforeach()

    distimgui_generate_plugin_identity(${target})
endfunction()

distimgui_v5_plugin(imgui_demo imgui_demo
    SOURCES
        ${PROJECT_SOURCE_DIR}/modules/imgui_demo/demo_window.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_demo.cpp)

distimgui_v5_plugin(imgui_fonts_stb imgui_fonts_stb
    SOURCES ${PROJECT_SOURCE_DIR}/modules/imgui_fonts_stb/fonts_stb.cpp)

distimgui_v5_plugin(imgui_renderer_null imgui_renderer_null
    SOURCES
        ${PROJECT_SOURCE_DIR}/modules/imgui_renderer_null/renderer_null.cpp
        ${PROJECT_SOURCE_DIR}/modules/imgui_renderer_null/imgui_impl_null.cpp)

distimgui_v5_plugin(imgui_ext_implot imgui_ext_implot
    SOURCES
        ${PROJECT_SOURCE_DIR}/modules/imgui_ext_implot/ext_implot.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot/implot.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot/implot_items.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot/implot_demo.cpp
    INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/third_party/implot)

distimgui_v5_plugin(imgui_ext_implot3d imgui_ext_implot3d
    SOURCES
        ${PROJECT_SOURCE_DIR}/modules/imgui_ext_implot3d/ext_implot3d.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d_items.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d_meshes.cpp
        ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d_demo.cpp
    INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/third_party/implot3d)

if(DISTIMGUI_BUILD_PLATFORM_GLFW)
    distimgui_v5_plugin(imgui_platform_glfw imgui_platform_glfw
        SOURCES
            ${PROJECT_SOURCE_DIR}/modules/imgui_platform_glfw/platform_glfw.cpp
            ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_glfw.cpp)
    target_link_libraries(imgui_platform_glfw PRIVATE glfw)
endif()

if(DISTIMGUI_BUILD_RENDERER_GL3)
    distimgui_v5_plugin(imgui_renderer_gl3 imgui_renderer_gl3
        SOURCES
            ${PROJECT_SOURCE_DIR}/modules/imgui_renderer_gl3/renderer_gl3.cpp
            ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_opengl3.cpp)
    target_link_libraries(imgui_renderer_gl3 PRIVATE OpenGL::GL)
endif()

if(WIN32 AND DISTIMGUI_BUILD_PLATFORM_WIN32)
    distimgui_v5_plugin(imgui_platform_win32 imgui_platform_win32
        SOURCES
            ${PROJECT_SOURCE_DIR}/modules/imgui_platform_win32/platform_win32.cpp
            ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_win32.cpp)
    target_link_libraries(imgui_platform_win32 PRIVATE dwmapi)
endif()

if(WIN32 AND DISTIMGUI_BUILD_RENDERER_DX11)
    distimgui_v5_plugin(imgui_renderer_dx11 imgui_renderer_dx11
        SOURCES
            ${PROJECT_SOURCE_DIR}/modules/imgui_renderer_dx11/renderer_dx11.cpp
            ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_dx11.cpp)
    target_link_libraries(imgui_renderer_dx11 PRIVATE d3d11 dxgi d3dcompiler)
endif()

# The plot demos call Demo-module helpers (ShowStyleSelector/ShowStyleEditor/ShowDemoWindow), which
# live in the demo plugin in this composition. Link against its import library.
foreach(_plot_plugin imgui_ext_implot imgui_ext_implot3d)
    target_link_libraries(${_plot_plugin} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/libimgui_demo.dll.a")
    add_dependencies(${_plot_plugin} imgui_demo)
endforeach()

# The freetype plugin is built too, so the module stays verifiable in this variant.
distimgui_v5_plugin(imgui_fonts_freetype imgui_fonts_freetype
    SOURCES
        ${PROJECT_SOURCE_DIR}/modules/imgui_fonts_freetype/fonts_freetype.cpp
        ${DISTIMGUI_VENDOR_DIR}/misc/freetype/imgui_freetype.cpp)
target_link_libraries(imgui_fonts_freetype PRIVATE Freetype::Freetype)
# A display module as a plugin: window, GL context, platform and renderer in one binary (ADR 0010).
distimgui_v5_plugin(imgui_display_glfw_gl3 imgui_display_glfw_gl3
    SOURCES
        ${PROJECT_SOURCE_DIR}/modules/imgui_display_glfw_gl3/display_glfw_gl3.cpp
        ${PROJECT_SOURCE_DIR}/modules/imgui_platform_glfw/platform_glfw.cpp
        ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_glfw.cpp
        ${PROJECT_SOURCE_DIR}/modules/imgui_renderer_gl3/renderer_gl3.cpp
        ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_opengl3.cpp)
target_link_libraries(imgui_display_glfw_gl3 PRIVATE glfw OpenGL::GL "${DISTIMGUI_V5_IMPORT_LIB}" dist_imgui_abi)