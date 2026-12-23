# V6 smoke test: static runtime, renderer as a plugin. The executable exports the runtime (the
# plugin imports it), links the renderer plugin's entry points at run time and renders a few frames.
add_executable(dist_imgui_v6_smoke main.cpp)
target_compile_options(dist_imgui_v6_smoke PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(dist_imgui_v6_smoke PRIVATE
    "DISTIMGUI_RENDERER_PLUGIN=\"${DISTIMGUI_V6_RENDERER_PLUGIN}\"")
target_link_libraries(dist_imgui_v6_smoke PRIVATE
    imgui_runtime_static imgui_demo imgui_fonts_stb imgui_platform_glfw dist_imgui_abi glfw OpenGL::GL)

set(DISTIMGUI_V6_DEF "${CMAKE_CURRENT_BINARY_DIR}/runtime_exports.def")
add_custom_command(OUTPUT "${DISTIMGUI_V6_DEF}"
    COMMAND ${CMAKE_COMMAND}
            -DNM=${CMAKE_NM}
            -DINPUT=$<TARGET_FILE:imgui_runtime_static>
            -DOUTPUT=${DISTIMGUI_V6_DEF}
            -P "${PROJECT_SOURCE_DIR}/tools/gen_def.cmake"
    DEPENDS imgui_runtime_static
    COMMENT "distimgui: exporting the runtime symbols for the V6 renderer plugin"
    VERBATIM)
set_source_files_properties("${DISTIMGUI_V6_DEF}" PROPERTIES GENERATED TRUE)
target_sources(dist_imgui_v6_smoke PRIVATE "${DISTIMGUI_V6_DEF}")
target_link_options(dist_imgui_v6_smoke PRIVATE
    "-Wl,${DISTIMGUI_V6_DEF}"
    -Wl,--export-all-symbols)

add_test(NAME v6_smoke COMMAND dist_imgui_v6_smoke)
