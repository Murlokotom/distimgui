# imgui_demo: primary conformance test (ADR 0002). Public API only.
distimgui_add_module(imgui_demo
    NAME imgui_demo
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        demo_window.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_demo.cpp
    PUBLIC_LIBS
        imgui_core
    DEFINES
        IMGUI_DEFINE_MATH_OPERATORS)
