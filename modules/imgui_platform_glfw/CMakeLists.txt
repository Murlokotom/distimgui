# imgui_platform_glfw: GLFW windowing, input and multi-viewport lifecycle (ADR 0004).
distimgui_add_module(imgui_platform_glfw
    NAME imgui_platform_glfw
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        platform_glfw.cpp
        ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_glfw.cpp
    PUBLIC_LIBS
        imgui_core
    PRIVATE_LIBS
        glfw
    CAPABILITIES "window.system=glfw")
