# imgui_renderer_null: no-op renderer plus the headless platform used by the golden demo.
distimgui_add_module(imgui_renderer_null
    NAME imgui_renderer_null
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        renderer_null.cpp
        ${DISTIMGUI_VENDOR_DIR}/backends/imgui_impl_null.cpp
    PUBLIC_LIBS
        imgui_core
    CAPABILITIES "renderer.api=null")
