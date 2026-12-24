# imgui_renderer_vulkan: Vulkan draw-data backend (ADR 0016). Optional: needs the Vulkan loader and
# headers, which MSYS2 provides as mingw-w64-ucrt-x86_64-vulkan-devel.
find_package(Vulkan REQUIRED)

distimgui_add_module(imgui_renderer_vulkan
    NAME imgui_renderer_vulkan
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        renderer_vulkan.cpp
        ${DISTIMGUI_IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
    PUBLIC_LIBS
        imgui_core
        Vulkan::Vulkan
    CAPABILITIES "renderer.api=vulkan")
