# An isolated OpenGL 3 renderer plugin (ADR 0018, stage C-2): no Dear ImGui header, its own GL loader.
find_package(OpenGL REQUIRED)
distimgui_add_isolated_plugin(isolated_renderer_gl3
    SOURCES plugin.cpp)
target_link_libraries(isolated_renderer_gl3 PRIVATE OpenGL::GL)
