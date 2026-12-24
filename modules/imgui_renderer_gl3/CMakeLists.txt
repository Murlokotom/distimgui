# imgui_renderer_gl3: OpenGL3 draw-data backend, including per-viewport rendering.
distimgui_add_module(imgui_renderer_gl3
    NAME imgui_renderer_gl3
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        renderer_gl3.cpp
        ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_opengl3.cpp
    PUBLIC_LIBS
        imgui_core
    PRIVATE_LIBS
        OpenGL::GL
    CAPABILITIES "renderer.api=opengl3")
