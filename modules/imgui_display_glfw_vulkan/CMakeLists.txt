# imgui_display_glfw_vulkan: display module (ADR 0010, ADR 0016). Owns the GLFW window, the Vulkan
# instance, device, swap chain and render pass, the GLFW platform backend and the Vulkan renderer.
# The bundled sources are the same files the standalone modules compile (ADR 0010).
find_package(glfw3 REQUIRED)
find_package(Vulkan REQUIRED)

distimgui_add_module(imgui_display_glfw_vulkan
    NAME imgui_display_glfw_vulkan
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        display_glfw_vulkan.cpp
        ${PROJECT_SOURCE_DIR}/modules/imgui_platform_glfw/platform_glfw.cpp
        ${PROJECT_SOURCE_DIR}/modules/imgui_renderer_vulkan/renderer_vulkan.cpp
        ${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_glfw.cpp
        ${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
    PUBLIC_LIBS
        imgui_core
        Vulkan::Vulkan
    PRIVATE_LIBS
        glfw
    DEFINES
        DISTIMGUI_HAVE_VULKAN
    CAPABILITIES "display.stack=glfw+vulkan")
