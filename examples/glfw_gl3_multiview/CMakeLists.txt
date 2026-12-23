# Interactive example: GLFW platform + OpenGL3 renderer with multi-viewport enabled.
# Proves the platform/renderer split from ADR 0004 on a real window.

add_executable(example_glfw_gl3_multiview main.cpp)
target_link_libraries(example_glfw_gl3_multiview
    PRIVATE imgui_core imgui_widgets imgui_demo imgui_fonts_stb imgui_platform_glfw imgui_renderer_gl3
            glfw OpenGL::GL)
target_compile_options(example_glfw_gl3_multiview PRIVATE -Wall -Wextra -Wpedantic)
