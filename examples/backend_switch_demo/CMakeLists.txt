# The hot-swap demo is the V6 executable: runtime, demo, fonts and the Win32 platform are static;
# renderers and plot libraries are plugins loaded at run time.
#
# It must be THE executable of the composition, because the plugins import the runtime from it and
# an import library is bound to one specific binary.
add_executable(dist_imgui_switch_demo main.cpp)
target_compile_options(dist_imgui_switch_demo PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(dist_imgui_switch_demo PRIVATE
    "DISTIMGUI_PLUGIN_RENDERER_GL3=\"${DISTIMGUI_V6_PLUGIN_RENDERER_GL3}\""
    "DISTIMGUI_PLUGIN_RENDERER_DX11=\"${DISTIMGUI_V6_PLUGIN_RENDERER_DX11}\""
    "DISTIMGUI_PLUGIN_IMPLOT=\"${DISTIMGUI_V6_PLUGIN_IMPLOT}\""
    "DISTIMGUI_PLUGIN_IMPLOT3D=\"${DISTIMGUI_V6_PLUGIN_IMPLOT3D}\"")
target_link_libraries(dist_imgui_switch_demo PRIVATE
    imgui_runtime_static imgui_demo imgui_fonts_stb imgui_platform_glfw dist_imgui_abi dist_imgui_loader
    glfw opengl32 d3d11 dxgi d3dcompiler)

# Export the runtime to the plugins (an executable's --export-all-symbols only covers symbols it
# itself references, so the .def is generated from the static library).
set(DISTIMGUI_V6_DEF "${CMAKE_CURRENT_BINARY_DIR}/runtime_exports.def")
add_custom_command(OUTPUT "${DISTIMGUI_V6_DEF}"
    COMMAND ${CMAKE_COMMAND}
            -DNM=${CMAKE_NM}
            "-DINPUT=$<TARGET_FILE:imgui_runtime_static>;$<TARGET_FILE:imgui_demo>;$<TARGET_FILE:imgui_fonts_stb>;$<TARGET_FILE:imgui_platform_glfw>"
            -DOUTPUT=${DISTIMGUI_V6_DEF}
            -P "${PROJECT_SOURCE_DIR}/tools/gen_def.cmake"
    DEPENDS imgui_runtime_static imgui_demo imgui_fonts_stb imgui_platform_glfw
    COMMENT "distimgui: exporting the runtime symbols for the V6 plugins"
    VERBATIM)
set_source_files_properties("${DISTIMGUI_V6_DEF}" PROPERTIES GENERATED TRUE)
target_sources(dist_imgui_switch_demo PRIVATE "${DISTIMGUI_V6_DEF}")
target_link_options(dist_imgui_switch_demo PRIVATE
    "-Wl,${DISTIMGUI_V6_DEF}"
    -Wl,--export-all-symbols)

add_test(NAME switch_smoke COMMAND dist_imgui_switch_demo)
set_tests_properties(switch_smoke PROPERTIES ENVIRONMENT "DISTIMGUI_SWITCH_SMOKE=1")

set(DISTIMGUI_EXEC_DESTINATION "exec/${DISTIMGUI_VARIANT_NAME}")
install(TARGETS dist_imgui_switch_demo RUNTIME DESTINATION "${DISTIMGUI_EXEC_DESTINATION}")
