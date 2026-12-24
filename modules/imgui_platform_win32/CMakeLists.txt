# imgui_platform_win32: native Win32 windowing and input, multi-viewport capable (ADR 0004).
distimgui_add_module(imgui_platform_win32
    NAME imgui_platform_win32
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        platform_win32.cpp
        ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_win32.cpp
    PUBLIC_LIBS
        imgui_core
    PRIVATE_LIBS
        dwmapi
    CAPABILITIES "window.system=win32")

if(DISTIMGUI_BUILD_RENDERER_VULKAN)
    # The surface hook needs the Vulkan headers; the platform module keeps them to itself.
    find_package(Vulkan REQUIRED)
    target_compile_definitions(imgui_platform_win32 PRIVATE DISTIMGUI_HAVE_VULKAN)
    target_link_libraries(imgui_platform_win32 PRIVATE Vulkan::Vulkan)
endif()
