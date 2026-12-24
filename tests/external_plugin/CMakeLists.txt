# S8-3: static composition + an external module shipped as a DLL.
#
# The executable links the runtime statically and exports it, so the plugin can import Dear ImGui
# from there; the plugin itself is loaded at run time (no import library in this executable).
add_executable(dist_imgui_ext_plugin_test main.cpp)
target_compile_options(dist_imgui_ext_plugin_test PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(dist_imgui_ext_plugin_test PRIVATE
    "DISTIMGUI_EXTERNAL_PLUGIN=\"${DISTIMGUI_EXT_PLUGIN_NAME}\"")
target_link_libraries(dist_imgui_ext_plugin_test PRIVATE
    imgui_core imgui_widgets imgui_demo imgui_fonts_stb imgui_renderer_null dist_imgui_abi dist_imgui_loader)

# Export the whole static runtime: --export-all-symbols alone covers only referenced symbols.
set(DISTIMGUI_EXT_DEF "${CMAKE_CURRENT_BINARY_DIR}/runtime_exports.def")
add_custom_command(OUTPUT "${DISTIMGUI_EXT_DEF}"
    COMMAND ${CMAKE_COMMAND}
            -DNM=${CMAKE_NM}
            "-DINPUT=$<TARGET_FILE:imgui_core>;$<TARGET_FILE:imgui_widgets>;$<TARGET_FILE:imgui_demo>;$<TARGET_FILE:imgui_fonts_stb>;$<TARGET_FILE:imgui_renderer_null>"
            -DOUTPUT=${DISTIMGUI_EXT_DEF}
            -P "${PROJECT_SOURCE_DIR}/tools/gen_def.cmake"
    DEPENDS imgui_core imgui_widgets imgui_demo imgui_fonts_stb imgui_renderer_null
    COMMENT "distimgui: exporting the static runtime for external plugins"
    VERBATIM)
set_source_files_properties("${DISTIMGUI_EXT_DEF}" PROPERTIES GENERATED TRUE)
target_sources(dist_imgui_ext_plugin_test PRIVATE "${DISTIMGUI_EXT_DEF}")
target_link_options(dist_imgui_ext_plugin_test PRIVATE
    "-Wl,${DISTIMGUI_EXT_DEF}"
    -Wl,--export-all-symbols)

add_test(NAME external_plugin COMMAND dist_imgui_ext_plugin_test)
