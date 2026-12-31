// An isolated plugin (ADR 0018): compiled without a single Dear ImGui header and without a link
// dependency on the host. It draws a gauge and a texture badge through the host's C services table
// and publishes its widgets in a static JSON manifest.
//
// The plugin owns its heap; the host owns its own. Nothing allocated here is freed there and vice
// versa. It may be built by another compiler with another C++ runtime than the host.

#include "sdk/distimgui_sdk.hpp"
#include "tunnel/distimgui_tunnel.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{
const float kPi = 3.14159265f;

struct State
{
    const distimgui_host_services* host;
    distimgui_texture_id badge;
    uint32_t badge_size;
};

State* g_state = nullptr;

/* ------------------------------------------------------------------ widgets */

// Gauge: label, value (0..1), size (default 160x90), colour (default blue). Same geometry as the
// in-tree example_gauge so the two can be compared pixel by pixel.
int32_t WidgetGauge(distimgui_arg* args, uint32_t count, int32_t* result)
{
    if (count < 1u)
    {
        return DISTIMGUI_CALL_TOO_FEW_ARGS;
    }
    if (count > 4u)
    {
        return DISTIMGUI_CALL_TOO_MANY_ARGS;
    }
    if (args[0].kind != DISTIMGUI_ARG_STR || args[0].value == nullptr)
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 1u && (args[1].kind != DISTIMGUI_ARG_FLOAT || args[1].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 2u && (args[2].kind != DISTIMGUI_ARG_VEC2 || args[2].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 3u && (args[3].kind != DISTIMGUI_ARG_VEC4 || args[3].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (g_state == nullptr)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }

    const distimgui::sdk::Host host(g_state->host);
    const char* label = static_cast<const char*>(args[0].value);
    float fraction = count > 1u ? *static_cast<float*>(args[1].value) : 0.0f;
    fraction = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);

    float size_x = 160.0f;
    float size_y = 90.0f;
    if (count > 2u)
    {
        const float* size = static_cast<const float*>(args[2].value);
        size_x = size[0];
        size_y = size[1];
    }

    float color[4] = {0.24f, 0.62f, 0.92f, 1.0f};
    if (count > 3u)
    {
        const float* rgba = static_cast<const float*>(args[3].value);
        for (int i = 0; i < 4; i++)
        {
            color[i] = rgba[i] < 0.0f ? 0.0f : (rgba[i] > 1.0f ? 1.0f : rgba[i]);
        }
    }

    float origin_x = 0.0f;
    float origin_y = 0.0f;
    host.cursor_screen_pos(&origin_x, &origin_y);
    const float center_x = origin_x + size_x * 0.5f;
    const float center_y = origin_y + size_y * 0.85f;
    const float radius = (size_x < size_y * 1.6f ? size_x : size_y * 1.6f) * 0.45f;

    const bool clicked = host.invisible_button(label, size_x, size_y);

    const uint32_t track = host.color(0.18f, 0.18f, 0.20f, 1.0f);
    const uint32_t needle = host.color(color[0], color[1], color[2], color[3]);
    const uint32_t text_color = host.color(0.85f, 0.85f, 0.88f, 1.0f);

    const float start = kPi;
    const float angle = start + kPi * fraction;

    host.path_arc_to(center_x, center_y, radius, start, 2.0f * kPi, 32);
    host.path_stroke(track, 0, 6.0f);

    host.path_arc_to(center_x, center_y, radius, start, angle, 32);
    host.path_stroke(needle, 0, 6.0f);

    const float tip_x = center_x + static_cast<float>(std::cos(static_cast<double>(angle))) * radius;
    const float tip_y = center_y + static_cast<float>(std::sin(static_cast<double>(angle))) * radius;
    host.line(center_x, center_y, tip_x, tip_y, needle, 2.0f);
    host.circle_filled(center_x, center_y, 4.0f, needle, 12);

    float text_w = 0.0f;
    float text_h = 0.0f;
    host.calc_text_size(label, static_cast<uint32_t>(std::strlen(label)), &text_w, &text_h);
    host.text(center_x - text_w * 0.5f, center_y + 6.0f, text_color, label, static_cast<uint32_t>(std::strlen(label)));

    if (result != nullptr)
    {
        *result = clicked ? 1 : 0;
    }
    return DISTIMGUI_CALL_OK;
}

// TextureBadge: label (unused visually, identifies the item), size (default 48x48), tint.
// Draws the plugin's own texture, created through the host from RGBA32 pixels.
int32_t WidgetTextureBadge(distimgui_arg* args, uint32_t count, int32_t* result)
{
    if (count < 1u)
    {
        return DISTIMGUI_CALL_TOO_FEW_ARGS;
    }
    if (count > 3u)
    {
        return DISTIMGUI_CALL_TOO_MANY_ARGS;
    }
    if (args[0].kind != DISTIMGUI_ARG_STR || args[0].value == nullptr)
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 1u && (args[1].kind != DISTIMGUI_ARG_VEC2 || args[1].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 2u && (args[2].kind != DISTIMGUI_ARG_VEC4 || args[2].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (g_state == nullptr || g_state->badge == 0)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }

    const distimgui::sdk::Host host(g_state->host);
    const char* label = static_cast<const char*>(args[0].value);
    float size_x = 48.0f;
    float size_y = 48.0f;
    if (count > 1u)
    {
        const float* size = static_cast<const float*>(args[1].value);
        size_x = size[0];
        size_y = size[1];
    }
    float tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    if (count > 2u)
    {
        const float* rgba = static_cast<const float*>(args[2].value);
        for (int i = 0; i < 4; i++)
        {
            tint[i] = rgba[i] < 0.0f ? 0.0f : (rgba[i] > 1.0f ? 1.0f : rgba[i]);
        }
    }

    float origin_x = 0.0f;
    float origin_y = 0.0f;
    host.cursor_screen_pos(&origin_x, &origin_y);
    const bool clicked = host.invisible_button(label, size_x, size_y);
    const uint32_t tint_col = host.color(tint[0], tint[1], tint[2], tint[3]);
    host.image(g_state->badge, origin_x, origin_y, origin_x + size_x, origin_y + size_y, 0.0f, 0.0f, 1.0f, 1.0f, tint_col);
    host.rect(origin_x, origin_y, origin_x + size_x, origin_y + size_y, host.color(0.0f, 0.0f, 0.0f, 0.55f), 3.0f, 1.0f);

    if (result != nullptr)
    {
        *result = clicked ? 1 : 0;
    }
    return DISTIMGUI_CALL_OK;
}

// Bump: value (int, in/out) is incremented by one and written back; returns the new value.
int32_t WidgetBump(distimgui_arg* args, uint32_t count, int32_t* result)
{
    if (count < 1u)
    {
        return DISTIMGUI_CALL_TOO_FEW_ARGS;
    }
    if (count > 1u)
    {
        return DISTIMGUI_CALL_TOO_MANY_ARGS;
    }
    if (args[0].kind != DISTIMGUI_ARG_INT || args[0].value == nullptr)
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    int32_t value = *static_cast<int32_t*>(args[0].value) + 1;
    *static_cast<int32_t*>(args[0].value) = value;
    if (result != nullptr)
    {
        *result = value;
    }
    return DISTIMGUI_CALL_OK;
}

const uint32_t kGaugeKinds[] = {DISTIMGUI_ARG_STR, DISTIMGUI_ARG_FLOAT, DISTIMGUI_ARG_VEC2, DISTIMGUI_ARG_VEC4};
const uint32_t kBadgeKinds[] = {DISTIMGUI_ARG_STR, DISTIMGUI_ARG_VEC2, DISTIMGUI_ARG_VEC4};
const uint32_t kBumpKinds[] = {DISTIMGUI_ARG_INT};

const distimgui_tunnel_entry kEntries[] = {
    {"Gauge", 1u, 4u, 1u, kGaugeKinds, &WidgetGauge},
    {"TextureBadge", 1u, 3u, 1u, kBadgeKinds, &WidgetTextureBadge},
    {"Bump", 1u, 1u, 1u, kBumpKinds, &WidgetBump},
};

/* ------------------------------------------------------------------ lifecycle */

void FillCheckerboard(unsigned char* pixels, uint32_t size)
{
    for (uint32_t y = 0; y < size; y++)
    {
        for (uint32_t x = 0; x < size; x++)
        {
            const bool light = ((x / 2u) + (y / 2u)) % 2u == 0;
            unsigned char* p = pixels + (y * size + x) * 4u;
            p[0] = light ? 230 : 60;
            p[1] = light ? 200 : 90;
            p[2] = light ? 90 : 160;
            p[3] = 255;
        }
    }
}

int32_t PluginInit(const distimgui_host_services* services, void** out_state, const char** out_reason)
{
    if (services == nullptr || out_state == nullptr)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host services are missing";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    *out_state = nullptr;
    const distimgui::sdk::Host host(services);
    if (!host.valid())
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host services table is too small";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }

    // Capability negotiation before any side effect: a host whose renderer cannot take RGBA32
    // textures is told so and the host keeps running without this plugin.
    const distimgui_render_caps caps = host.render_caps();
    if ((caps.pixel_formats & DISTIMGUI_TEXTURE_RGBA32) == 0)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "RGBA32 textures are not supported by this host's renderer";
        }
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }

    State* state = new State();
    state->host = services;
    state->badge = 0;
    state->badge_size = 8;

    unsigned char pixels[8 * 8 * 4];
    FillCheckerboard(pixels, state->badge_size);
    if (!host.texture_create_rgba(state->badge_size, state->badge_size, pixels, sizeof(pixels), &state->badge))
    {
        delete state;
        if (out_reason != nullptr)
        {
            *out_reason = "texture_create failed";
        }
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }

    if (host.raw()->tunnel_register(host.raw()->user, "acme", kEntries, 3u) != 0)
    {
        host.texture_destroy(state->badge);
        delete state;
        if (out_reason != nullptr)
        {
            *out_reason = "tunnel registration failed";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }

    g_state = state;
    *out_state = state;
    return DISTIMGUI_PLUGIN_OK;
}

void PluginShutdown(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    if (state == nullptr)
    {
        return;
    }
    if (state->host != nullptr && state->badge != 0)
    {
        state->host->texture_destroy(state->host->user, state->badge);
    }
    g_state = nullptr;
    delete state;
}

const char* PluginManifest(void)
{
    static const std::string manifest = []()
    {
#if defined(__clang__)
        const char* compiler = "clang " __clang_version__;
#elif defined(__GNUC__)
        const char* compiler = "gcc " __VERSION__;
#else
        const char* compiler = "unknown";
#endif
        distimgui::sdk::Manifest m("acme.gauge", "Acme gauges", "0.1.0", compiler);
        m.capability("widgets", "true")
            .capability("textures", "true")
            .requirement("texture_format", "RGBA32")
            .widget("acme", "Gauge", "str,float,vec2,vec4", 1, 4, "int", "Semicircular gauge: label, value 0..1, size (default 160x90), colour")
            .widget("acme",
                    "TextureBadge",
                    "str,vec2,vec4",
                    1,
                    3,
                    "int",
                    "Draws the plugin's own checkerboard texture: label, size (default 48x48), tint")
            .widget("acme", "Bump", "int", 1, 1, "int", "Increments an integer argument in place and writes it back; returns the new value");
        return m.json();
    }();
    return manifest.c_str();
}

const distimgui_plugin_export kExport = {
    /* A C-ABI v1 descriptor: struct_size covers only the original fields; the appended fields
     * below are present in memory but the loader must ignore them for an old-sized descriptor. */
    static_cast<uint32_t>(offsetof(distimgui_plugin_export, flags)),
    DISTIMGUI_PLUGIN_ISOLATION_C_ABI,
    DISTIMGUI_HOST_SERVICES_VERSION,
    DISTIMGUI_HOST_SERVICES_VERSION,
    "acme.gauge",
    "Acme gauges",
    "0.1.0",
#if defined(__clang__)
    "clang " __clang_version__,
#elif defined(__GNUC__)
    "gcc " __VERSION__,
#else
    "unknown",
#endif
    &PluginInit,
    &PluginShutdown,
    nullptr, /* frame: widgets are called through the tunnel */
    &PluginManifest,
    0u,      /* flags */
    0u,      /* reserved */
    nullptr, /* imgui_abi */
    nullptr, /* after_load */
    nullptr, /* before_unload */
    nullptr, /* begin_frame */
    nullptr, /* end_frame */
    nullptr, /* recover */
};
}  // namespace

extern "C" DISTIMGUI_PLUGIN_API const distimgui_plugin_export* distimgui_plugin_export_v1(void)
{
    return &kExport;
}
