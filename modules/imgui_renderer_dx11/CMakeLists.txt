# imgui_renderer_dx11: Direct3D 11 draw-data backend, per-viewport rendering.
distimgui_add_module(imgui_renderer_dx11
    NAME imgui_renderer_dx11
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        renderer_dx11.cpp
        ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_dx11.cpp
    PUBLIC_LIBS
        imgui_core
    PRIVATE_LIBS
        d3d11 dxgi d3dcompiler
    CAPABILITIES "renderer.api=d3d11")
