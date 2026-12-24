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

if(DISTIMGUI_BUILD_RENDERER_VULKAN)
    # The surface hook needs the Vulkan headers; the platform module keeps them to itself.
    find_package(Vulkan REQUIRED)
    target_compile_definitions(imgui_platform_glfw PRIVATE DISTIMGUI_HAVE_VULKAN)
    target_link_libraries(imgui_platform_glfw PRIVATE Vulkan::Vulkan)
endif()
