# dist_imgui: the V1 monolithic bundle.
#
# One shared library containing every functional module, consumed through an import library.
# The consumer keeps using the plain Dear ImGui API plus the small dist/ entry points.
#
# Font rasterizer is a build choice of the bundle: imgui_fonts_stb or imgui_fonts_freetype
# (the two modules export the same symbols, so only one can live inside the bundle).

if(NOT DISTIMGUI_BUNDLE_FONT)
    set(DISTIMGUI_BUNDLE_FONT "stb")
endif()

set(_sources
    ${DISTIMGUI_VENDOR_DIR}/imgui.cpp
    ${DISTIMGUI_VENDOR_DIR}/imgui_draw.cpp
    ${DISTIMGUI_VENDOR_DIR}/imgui_tables.cpp
    ${DISTIMGUI_VENDOR_DIR}/imgui_widgets.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../imgui_demo/demo_window.cpp
    ${DISTIMGUI_VENDOR_DIR}/imgui_demo.cpp
    ${PROJECT_SOURCE_DIR}/modules/imgui_renderer_null/imgui_impl_null.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../imgui_renderer_null/renderer_null.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../imgui_platform_glfw/platform_glfw.cpp
    ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_glfw.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../imgui_renderer_gl3/renderer_gl3.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../imgui_display_glfw_gl3/display_glfw_gl3.cpp
    ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_opengl3.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../imgui_ext_implot/ext_implot.cpp
    ${DISTIMGUI_IMPLOT_DIR}/implot.cpp
    ${DISTIMGUI_IMPLOT_DIR}/implot_items.cpp
    ${DISTIMGUI_IMPLOT_DIR}/implot_demo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../imgui_ext_implot3d/ext_implot3d.cpp
    ${DISTIMGUI_IMPLOT3D_DIR}/implot3d.cpp
    ${DISTIMGUI_IMPLOT3D_DIR}/implot3d_items.cpp
    ${DISTIMGUI_IMPLOT3D_DIR}/implot3d_meshes.cpp
    ${DISTIMGUI_IMPLOT3D_DIR}/implot3d_demo.cpp)

set(_private_libs glfw OpenGL::GL)

if(DISTIMGUI_BUNDLE_FONT STREQUAL "freetype")
    list(APPEND _sources
        ${CMAKE_CURRENT_SOURCE_DIR}/../imgui_fonts_freetype/fonts_freetype.cpp
        ${DISTIMGUI_VENDOR_DIR}/misc/freetype/imgui_freetype.cpp)
    list(APPEND _private_libs Freetype::Freetype)
else()
    list(APPEND _sources ${CMAKE_CURRENT_SOURCE_DIR}/../imgui_fonts_stb/fonts_stb.cpp)
endif()

if(DISTIMGUI_V2)
    set_source_files_properties("${DISTIMGUI_FACADE_DIR}/distimgui_api_table.cpp"
        PROPERTIES GENERATED TRUE COMPILE_OPTIONS "-w")
    list(APPEND _sources "${DISTIMGUI_FACADE_DIR}/distimgui_api_table.cpp")
endif()

# The bundle contains several renderers; only the GL3 one exports distimgui_renderer_caps.
set_source_files_properties(
    "${CMAKE_CURRENT_SOURCE_DIR}/../imgui_renderer_null/renderer_null.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../imgui_renderer_dx11/renderer_dx11.cpp"
    PROPERTIES COMPILE_DEFINITIONS "DISTIMGUI_NO_RENDERER_CAPS")

distimgui_add_module(dist_imgui
    NAME dist_imgui
    TYPE SHARED
    SOURCES ${_sources}
    PRIVATE_LIBS ${_private_libs}
    DEFINES IMGUI_DEFINE_MATH_OPERATORS)

if(DISTIMGUI_V2)
    add_dependencies(dist_imgui distimgui_facade)
endif()

target_include_directories(dist_imgui SYSTEM PRIVATE
    "${DISTIMGUI_IMPLOT_DIR}"
    "${DISTIMGUI_IMPLOT3D_DIR}")

# The bundle packages several modules, so it publishes every info function a consumer may ask for.
distimgui_add_module_info(dist_imgui imgui_runtime imgui_runtime)
distimgui_add_module_info(dist_imgui imgui_demo imgui_demo)
distimgui_add_module_info(dist_imgui imgui_renderer_null imgui_renderer_null)
distimgui_add_module_info(dist_imgui imgui_fonts_stb imgui_fonts_stb)
distimgui_add_module_info(dist_imgui imgui_platform_glfw imgui_platform_glfw)
distimgui_add_module_info(dist_imgui imgui_renderer_gl3 imgui_renderer_gl3)

if(DISTIMGUI_BUNDLE_FONT STREQUAL "freetype")
    distimgui_add_module_info(dist_imgui imgui_fonts_freetype imgui_fonts_freetype)
endif()

# Every module name used elsewhere in the tree forwards to the bundle, so consumer CMake code
# does not depend on the packaging variant.
foreach(_alias imgui_core imgui_widgets imgui_demo imgui_renderer_null imgui_platform_glfw imgui_renderer_gl3)
    add_library(${_alias} INTERFACE)
    target_link_libraries(${_alias} INTERFACE dist_imgui)
endforeach()

add_library(imgui_fonts_stb INTERFACE)
target_link_libraries(imgui_fonts_stb INTERFACE dist_imgui)

if(DISTIMGUI_BUNDLE_FONT STREQUAL "freetype")
    add_library(imgui_fonts_freetype INTERFACE)
    target_link_libraries(imgui_fonts_freetype INTERFACE dist_imgui)
endif()
