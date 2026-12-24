# imgui_display_glfw_gl3: a display module (ADR 0010). Owns the window, the OpenGL context, the GLFW
# platform backend and the OpenGL3 renderer. The application includes none of those headers.
distimgui_add_module(imgui_display_glfw_gl3
    NAME imgui_display_glfw_gl3
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        display_glfw_gl3.cpp
    PUBLIC_LIBS
        imgui_core
    PRIVATE_LIBS
        imgui_platform_glfw
        imgui_renderer_gl3
        glfw
        OpenGL::GL
        opengl32
    CAPABILITIES "display.stack=glfw+opengl3")
