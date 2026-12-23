# imgui_widgets: built-in widgets. Bidirectional coupling with core is documented in
# doc/01-source-map.md section 3; in this static variant the linker resolves it.
distimgui_add_module(imgui_widgets
    NAME imgui_widgets
    SOURCES
        ${DISTIMGUI_VENDOR_DIR}/imgui_widgets.cpp
    PUBLIC_LIBS
        imgui_core
    DEFINES
        IMGUI_DEFINE_MATH_OPERATORS)
