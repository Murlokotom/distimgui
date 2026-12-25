# An isolated display plugin (ADR 0018, stage D): GLFW window + OpenGL 3 context + input + the
# isolated GL3 renderer compiled into the same library. No Dear ImGui header, no host import.
find_package(glfw3 REQUIRED)
find_package(OpenGL REQUIRED)
distimgui_add_isolated_plugin(isolated_display_glfw_gl3
    SOURCES
        display.cpp
        ../plugin_isolated_renderer_gl3/plugin.cpp)
target_link_libraries(isolated_display_glfw_gl3 PRIVATE glfw OpenGL::GL)
