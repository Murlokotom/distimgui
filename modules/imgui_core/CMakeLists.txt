# imgui_core: the only module that compiles imgui.cpp (doc/02-abi-contract.md section 2).
distimgui_add_module(imgui_core
    NAME imgui_core
    SOURCES
        ${DISTIMGUI_VENDOR_DIR}/imgui.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_draw.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_tables.cpp
    DEFINES
        IMGUI_DEFINE_MATH_OPERATORS)
