// Verifies that every target compiling Dear ImGui headers receives the generated helper imconfig
// through IMGUI_USER_CONFIG="distimgui_imconfig.h" and that the advertised layout matches it.

#include "imgui.h"

#include "dist/distimgui_config.h"

#include <cstdio>

#if !defined(IMGUI_USER_CONFIG)
#error "IMGUI_USER_CONFIG is not defined: link DistImgui::imgui_config or DistImgui::runtime"
#endif

#if DISTIMGUI_IMCONFIG_DRAW_IDX_32
static_assert(sizeof(ImDrawIdx) == 4, "32-bit ImDrawIdx expected");
#else
static_assert(sizeof(ImDrawIdx) == 2, "16-bit ImDrawIdx expected");
#endif

#if DISTIMGUI_IMCONFIG_WCHAR32
#if !defined(IMGUI_USE_WCHAR32)
#error "DISTIMGUI_IMCONFIG_WCHAR32 is on but IMGUI_USE_WCHAR32 is missing"
#endif
static_assert(sizeof(ImWchar) == 4, "32-bit ImWchar expected");
#else
#if defined(IMGUI_USE_WCHAR32)
#error "IMGUI_USE_WCHAR32 is defined but DISTIMGUI_IMCONFIG_WCHAR32 is off"
#endif
static_assert(sizeof(ImWchar) == 2, "16-bit ImWchar expected");
#endif

#if DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS
#if !defined(IMGUI_DISABLE_DEBUG_TOOLS)
#error "DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS is on but IMGUI_DISABLE_DEBUG_TOOLS is missing"
#endif
#else
#if defined(IMGUI_DISABLE_DEBUG_TOOLS)
#error "IMGUI_DISABLE_DEBUG_TOOLS is defined but DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS is off"
#endif
#endif

int main()
{
    std::printf("imconfig: draw_idx=%zu wchar=%zu debug_tools=%d legacy_crc32=%d sse_off=%d\n",
                sizeof(ImDrawIdx),
                sizeof(ImWchar),
                DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS,
                DISTIMGUI_IMCONFIG_USE_LEGACY_CRC32_ADLER,
                DISTIMGUI_IMCONFIG_DISABLE_SSE);
    return 0;
}
