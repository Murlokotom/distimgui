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
