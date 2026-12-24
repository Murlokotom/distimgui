# imgui_display_win32_dx11: display module (ADR 0010). Owns the Win32 window, the Direct3D 11 device
# and swap chain, the Win32 platform backend and the DX11 renderer.
distimgui_add_module(imgui_display_win32_dx11
    NAME imgui_display_win32_dx11
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        display_win32_dx11.cpp
    PUBLIC_LIBS
        imgui_core
    PRIVATE_LIBS
        imgui_platform_win32
        imgui_renderer_dx11
        d3d11
        dxgi
        d3dcompiler
        dwmapi
    CAPABILITIES "display.stack=win32+d3d11")
