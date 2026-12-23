#include "imgui.h"

#include "dist/distimgui_fonts.h"
#include "misc/freetype/imgui_freetype.h"

namespace
{
const char* const kModuleName = "imgui_fonts_freetype";
const char* const kRasterizerName = "freetype";
}  // namespace

extern "C" const char* distimgui_fonts_module(void)
{
    return kModuleName;
}

extern "C" const char* distimgui_fonts_rasterizer(void)
{
    return kRasterizerName;
}

extern "C" int distimgui_fonts_apply(void)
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
