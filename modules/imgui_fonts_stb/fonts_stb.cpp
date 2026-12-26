#include "imgui.h"
#include "imgui_internal.h"  // ImFontAtlasGetFontLoaderForStbTruetype()

#include "dist/distimgui_fonts.h"

namespace
{
const char* const kModuleName = "imgui_fonts_stb";
const char* const kRasterizerName = "stb_truetype";
}  // namespace

extern "C" int distimgui_fonts_apply_stb(void)
{
    if (ImGui::GetCurrentContext() == nullptr)
    {
        return 1;
    }

    const ImFontLoader* loader = ImFontAtlasGetFontLoaderForStbTruetype();
    if (loader == nullptr)
    {
        return 2;
    }

    ImGui::GetIO().Fonts->SetFontLoader(loader);
    return 0;
}

#if defined(_WIN32)
#define DISTIMGUI_FONT_API __declspec(dllexport)
#else
#define DISTIMGUI_FONT_API __attribute__((visibility("default")))
#endif

extern "C" DISTIMGUI_FONT_API int distimgui_font_plugin_anchor_stb(void)
{
    return 0;
}

namespace
{
struct StbFontRegistrar
{
    StbFontRegistrar()
    {
        distimgui_fonts_register(kRasterizerName, &distimgui_fonts_apply_stb);
    }
};
const StbFontRegistrar g_stb_font_registrar;
}  // namespace
