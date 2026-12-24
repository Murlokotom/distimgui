# imgui_fonts_stb: font facade using the built-in stb_truetype loader (ADR 0003).
distimgui_add_module(imgui_fonts_stb
    NAME imgui_fonts_stb
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        fonts_stb.cpp
    PUBLIC_LIBS
        imgui_core
    CAPABILITIES "fonts.rasterizer=stb")
