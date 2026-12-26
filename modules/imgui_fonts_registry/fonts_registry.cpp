#include "dist/distimgui_fonts.h"

#include <cstdio>
#include <cstring>

namespace
{
const int kMaxFonts = 8;

struct FontEntry
{
    const char* name = nullptr;
    distimgui_font_apply_fn apply = nullptr;
};

struct FontRegistry
{
    FontEntry entries[kMaxFonts];
    int count = 0;
    char selected[64] = {0};
};

FontRegistry& Registry()
{
    static FontRegistry registry;
    return registry;
}

const char* DefaultName()
{
    FontRegistry& registry = Registry();
    for (int i = 0; i < registry.count; i++)
    {
        if (registry.entries[i].name != nullptr && std::strcmp(registry.entries[i].name, "stb_truetype") == 0)
        {
            return registry.entries[i].name;
        }
    }
    return registry.count > 0 ? registry.entries[0].name : "";
}
}  // namespace

extern "C" const char* distimgui_fonts_module(void)
{
    return "distimgui_fonts";
}

extern "C" const char* distimgui_fonts_rasterizer(void)
{
    const char* selected = distimgui_fonts_selected();
    return selected != nullptr ? selected : "";
}

extern "C" int distimgui_fonts_register(const char* rasterizer, distimgui_font_apply_fn apply)
{
    if (rasterizer == nullptr || rasterizer[0] == '\0' || apply == nullptr)
    {
        return 1;
    }
    FontRegistry& registry = Registry();
    for (int i = 0; i < registry.count; i++)
    {
        if (std::strcmp(registry.entries[i].name, rasterizer) == 0)
        {
            registry.entries[i].apply = apply;
            return 0;
        }
    }
    if (registry.count >= kMaxFonts)
    {
        return 2;
    }
    registry.entries[registry.count].name = rasterizer;
    registry.entries[registry.count].apply = apply;
    registry.count++;
    return 0;
}

extern "C" int distimgui_fonts_count(void)
{
    return Registry().count;
}

extern "C" const char* distimgui_fonts_name(int index)
{
    FontRegistry& registry = Registry();
    if (index < 0 || index >= registry.count)
    {
        return "";
    }
    return registry.entries[index].name;
}

extern "C" int distimgui_fonts_select(const char* rasterizer)
{
    if (rasterizer == nullptr || rasterizer[0] == '\0')
    {
        Registry().selected[0] = '\0';
        return 0;
    }
    FontRegistry& registry = Registry();
    for (int i = 0; i < registry.count; i++)
    {
        if (std::strcmp(registry.entries[i].name, rasterizer) == 0)
        {
            std::snprintf(registry.selected, sizeof(registry.selected), "%s", rasterizer);
            return 0;
        }
    }
    return 1;
}

extern "C" const char* distimgui_fonts_selected(void)
{
    FontRegistry& registry = Registry();
    if (registry.selected[0] == '\0')
    {
        return DefaultName();
    }
    return registry.selected;
}

extern "C" int distimgui_fonts_apply(void)
{
    FontRegistry& registry = Registry();
    const char* selected = registry.selected[0] != '\0' ? registry.selected : DefaultName();
    if (selected == nullptr || selected[0] == '\0')
    {
        return 3;
    }
    for (int i = 0; i < registry.count; i++)
    {
        if (std::strcmp(registry.entries[i].name, selected) == 0 && registry.entries[i].apply != nullptr)
        {
            return registry.entries[i].apply();
        }
    }
    return 4;
}
