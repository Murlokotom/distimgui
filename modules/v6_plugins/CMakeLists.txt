# V6 packaging: renderers and plot libraries as plugins. The runtime, demo, fonts and the Win32
# platform are linked statically into the executable, which exports the runtime to the plugins.
#
# Built after the executable, which produces the import library (tools/build_v5.cmake with
# EXE_TARGET=dist_imgui_switch_demo).

if(DISTIMGUI_V6_PLUGINS)
    add_custom_command(OUTPUT "${DISTIMGUI_V6_IMPORT_LIB}"
        COMMAND ${CMAKE_COMMAND} -E touch "${DISTIMGUI_V6_IMPORT_LIB}"
        DEPENDS dist_imgui_switch_demo
        COMMENT "distimgui: V6 plugin import library"
        VERBATIM)

    # The plugin cannot re-export the runtime's hash (it imports it), so it reports the hash it was
    # built against through its own symbol.
    set(_plugin_hash "${CMAKE_CURRENT_BINARY_DIR}/plugin_abi_hash.cpp")
    file(WRITE "${_plugin_hash}"
        "// GENERATED - do not edit.\n"
        "extern \"C\" const char* distimgui_plugin_abi(void) { return \"${DISTIMGUI_ABI_HASH}\"; }\n")

    function(distimgui_v6_plugin target)
        cmake_parse_arguments(P "" "" "SOURCES;INCLUDE_DIRS" ${ARGN})
        add_library(${target} SHARED ${P_SOURCES} "${CMAKE_CURRENT_BINARY_DIR}/plugin_abi_hash.cpp")
        add_dependencies(${target} dist_imgui_switch_demo)
        target_include_directories(${target}
            PUBLIC "${PROJECT_SOURCE_DIR}/include"
            SYSTEM PUBLIC "${DISTIMGUI_VENDOR_DIR}")
        if(P_INCLUDE_DIRS)
            target_include_directories(${target} SYSTEM PUBLIC ${P_INCLUDE_DIRS})
        endif()
        target_compile_features(${target} PUBLIC cxx_std_11)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        target_compile_definitions(${target} PRIVATE IMGUI_DEFINE_MATH_OPERATORS)
        target_link_libraries(${target} PRIVATE dist_imgui_abi "${DISTIMGUI_V6_IMPORT_LIB}")
        target_link_options(${target} PRIVATE -Wl,--export-all-symbols -Wl,--enable-runtime-pseudo-reloc)
        distimgui_generate_plugin_identity(${target})
        foreach(_source IN LISTS P_SOURCES)
            if(_source MATCHES "third_party")
                set_source_files_properties("${_source}" PROPERTIES COMPILE_OPTIONS "-w")
            endif()
        endforeach()
    endfunction()

    distimgui_v6_plugin(imgui_renderer_gl3
        SOURCES
            ${PROJECT_SOURCE_DIR}/modules/imgui_renderer_gl3/renderer_gl3.cpp
            ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_opengl3.cpp)
    target_link_libraries(imgui_renderer_gl3 PRIVATE opengl32 "${DISTIMGUI_V6_IMPORT_LIB}")

    if(WIN32 AND DISTIMGUI_BUILD_RENDERER_DX11)
        distimgui_v6_plugin(imgui_renderer_dx11
            SOURCES
                ${PROJECT_SOURCE_DIR}/modules/imgui_renderer_dx11/renderer_dx11.cpp
                ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_dx11.cpp)
        target_link_libraries(imgui_renderer_dx11 PRIVATE d3d11 dxgi d3dcompiler "${DISTIMGUI_V6_IMPORT_LIB}")
    endif()

    # Plot libraries are plugins too: loaded, used and unloaded while the demo runs.
    distimgui_v6_plugin(imgui_ext_implot
        SOURCES
            ${PROJECT_SOURCE_DIR}/modules/imgui_ext_implot/ext_implot.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot/implot.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot/implot_items.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot/implot_demo.cpp
        INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/third_party/implot)


    distimgui_v6_plugin(imgui_ext_implot3d
        SOURCES
            ${PROJECT_SOURCE_DIR}/modules/imgui_ext_implot3d/ext_implot3d.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d_items.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d_meshes.cpp
            ${PROJECT_SOURCE_DIR}/third_party/implot3d/implot3d_demo.cpp
        INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/third_party/implot3d)

endif()
