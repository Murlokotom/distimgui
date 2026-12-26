#include "imgui.h"

#include "dist/distimgui_fonts.h"
#include "misc/freetype/imgui_freetype.h"

namespace
{
const char* const kModuleName = "imgui_fonts_freetype";
const char* const kRasterizerName = "freetype";
}  // namespace

extern "C" int distimgui_fonts_apply_freetype(void)
{
    if (ImGui::GetCurrentContext() == nullptr)
    {
        return 1;
    }

    const ImFontLoader* loader = ImGuiFreeType::GetFontLoader();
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

extern "C" DISTIMGUI_FONT_API int distimgui_font_plugin_anchor_freetype(void)
{
    return 0;
}

namespace
{
struct FreeTypeFontRegistrar
{
    FreeTypeFontRegistrar()
    {
        distimgui_fonts_register(kRasterizerName, &distimgui_fonts_apply_freetype);
    }
};
const FreeTypeFontRegistrar g_freetype_font_registrar;
}  // namespace
