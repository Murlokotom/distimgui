#include "imgui.h"
#include "imgui_internal.h"  // ImFontAtlasGetFontLoaderForStbTruetype()

#include "dist/distimgui_fonts.h"

namespace
{
const char* const kModuleName = "imgui_fonts_stb";
const char* const kRasterizerName = "stb_truetype";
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

    const ImFontLoader* loader = ImFontAtlasGetFontLoaderForStbTruetype();
    if (loader == nullptr)
    {
        return 2;
    }

    ImGui::GetIO().Fonts->SetFontLoader(loader);
    return 0;
}
