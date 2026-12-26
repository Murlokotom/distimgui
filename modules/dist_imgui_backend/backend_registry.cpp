#include "dist/distimgui_backend.h"
#include "dist/distimgui_display.h"
#include "renderer/distimgui_renderer_caps.h"

#include <cstdio>
#include <cstring>

namespace
{
const int kMaxBackends = 16;

struct BackendRegistry
{
    distimgui_backend_fns entries[kMaxBackends];
    int count = 0;
    int current = -1;
};

BackendRegistry& Registry()
{
    static BackendRegistry registry;
    return registry;
}
}  // namespace

extern "C" int distimgui_backend_register(const distimgui_backend_fns* fns)
{
    if (fns == nullptr || fns->name == nullptr || fns->name[0] == '\0' || fns->create == nullptr)
    {
        return 1;
    }
    BackendRegistry& registry = Registry();
    for (int i = 0; i < registry.count; i++)
    {
        if (std::strcmp(registry.entries[i].name, fns->name) == 0)
        {
            registry.entries[i] = *fns;
            return 0;
        }
    }
    if (registry.count >= kMaxBackends)
    {
        return 2;
    }
    registry.entries[registry.count] = *fns;
    if (registry.current < 0)
    {
        registry.current = registry.count;
    }
    registry.count++;
    return 0;
}

extern "C" int distimgui_backend_count(void)
{
    return Registry().count;
}

extern "C" const char* distimgui_backend_name(int index)
{
    BackendRegistry& registry = Registry();
    if (index < 0 || index >= registry.count)
    {
        return "";
    }
    return registry.entries[index].name;
}

extern "C" int distimgui_backend_select(const char* name)
{
    if (name == nullptr)
    {
        return 1;
    }
    BackendRegistry& registry = Registry();
    for (int i = 0; i < registry.count; i++)
    {
        if (std::strcmp(registry.entries[i].name, name) == 0)
        {
            registry.current = i;
            return 0;
        }
    }
    return 1;
}

extern "C" const char* distimgui_backend_current(void)
{
    BackendRegistry& registry = Registry();
    if (registry.current < 0 || registry.current >= registry.count)
    {
        return "";
    }
    return registry.entries[registry.current].name;
}

extern "C" int distimgui_display_create(const distimgui_display_desc* description, distimgui_display** out_display)
{
    BackendRegistry& registry = Registry();
    if (registry.current < 0 || registry.current >= registry.count || registry.entries[registry.current].create == nullptr)
    {
        if (out_display != nullptr)
        {
            *out_display = nullptr;
        }
        return 10;
    }
    return registry.entries[registry.current].create(description, out_display);
}

extern "C" int distimgui_display_new_frame(distimgui_display* display)
{
    BackendRegistry& registry = Registry();
    if (registry.current < 0 || registry.current >= registry.count || registry.entries[registry.current].new_frame == nullptr)
    {
        return 1;
    }
    return registry.entries[registry.current].new_frame(display);
}

extern "C" void distimgui_display_present(distimgui_display* display)
{
    BackendRegistry& registry = Registry();
    if (registry.current >= 0 && registry.current < registry.count && registry.entries[registry.current].present != nullptr)
    {
        registry.entries[registry.current].present(display);
    }
}

extern "C" void distimgui_display_size(const distimgui_display* display, int* width, int* height)
{
    BackendRegistry& registry = Registry();
    if (registry.current >= 0 && registry.current < registry.count && registry.entries[registry.current].size != nullptr)
    {
        registry.entries[registry.current].size(display, width, height);
        return;
    }
    if (width != nullptr)
    {
        *width = 0;
    }
    if (height != nullptr)
    {
        *height = 0;
    }
}

extern "C" int distimgui_display_run(distimgui_display* display, distimgui_ui_frame frame, void* user)
{
    BackendRegistry& registry = Registry();
    if (registry.current < 0 || registry.current >= registry.count || registry.entries[registry.current].run == nullptr)
    {
        return 1;
    }
    return registry.entries[registry.current].run(display, frame, user);
}

extern "C" void distimgui_display_destroy(distimgui_display* display)
{
    BackendRegistry& registry = Registry();
    if (registry.current >= 0 && registry.current < registry.count && registry.entries[registry.current].destroy != nullptr)
    {
        registry.entries[registry.current].destroy(display);
    }
}

extern "C" int distimgui_display_screenshot(distimgui_display* display, const char* path)
{
    BackendRegistry& registry = Registry();
    if (registry.current < 0 || registry.current >= registry.count || registry.entries[registry.current].screenshot == nullptr)
    {
        return 1;
    }
    return registry.entries[registry.current].screenshot(display, path);
}

extern "C" int distimgui_display_screenshot_rgba(const distimgui_display* display, unsigned char* rgba, int capacity, int* width, int* height)
{
    BackendRegistry& registry = Registry();
    if (registry.current < 0 || registry.current >= registry.count || registry.entries[registry.current].screenshot_rgba == nullptr)
    {
        if (width != nullptr)
        {
            *width = 0;
        }
        if (height != nullptr)
        {
            *height = 0;
        }
        return 1;
    }
    return registry.entries[registry.current].screenshot_rgba(display, rgba, capacity, width, height);
}

extern "C" int distimgui_display_set_fullscreen(distimgui_display* display, int fullscreen)
{
    BackendRegistry& registry = Registry();
    if (registry.current < 0 || registry.current >= registry.count || registry.entries[registry.current].set_fullscreen == nullptr)
    {
        return 1;
    }
    return registry.entries[registry.current].set_fullscreen(display, fullscreen);
}

extern "C" int distimgui_display_is_fullscreen(const distimgui_display* display)
{
    BackendRegistry& registry = Registry();
    if (registry.current < 0 || registry.current >= registry.count || registry.entries[registry.current].is_fullscreen == nullptr)
    {
        return 0;
    }
    return registry.entries[registry.current].is_fullscreen(display);
}

extern "C" int distimgui_renderer_caps(distimgui_render_caps* out)
{
    if (out == nullptr)
    {
        return 1;
    }
    distimgui_render_caps caps = {};
    caps.struct_size = sizeof(caps);
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "distimgui");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    caps.native_texture_kind = DISTIMGUI_NATIVE_TEXTURE_NONE;
    caps.flags = DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES;
    *out = caps;
    return 0;
}
