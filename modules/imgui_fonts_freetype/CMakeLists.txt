# imgui_fonts_freetype: font facade using the FreeType ImFontLoader (ADR 0003).
# IMGUI_ENABLE_FREETYPE is deliberately NOT defined anywhere: the module installs the
# loader explicitly at runtime.
distimgui_add_module(imgui_fonts_freetype
    NAME imgui_fonts_freetype
    TYPE ${DISTIMGUI_PERIPHERAL_TYPE}
    SOURCES
        fonts_freetype.cpp
        ${DISTIMGUI_VENDOR_DIR}/misc/freetype/imgui_freetype.cpp
    PUBLIC_LIBS
        imgui_core
    PRIVATE_LIBS
        Freetype::Freetype
    CAPABILITIES "fonts.rasterizer=freetype")
