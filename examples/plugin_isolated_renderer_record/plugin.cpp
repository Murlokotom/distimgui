// An isolated renderer test double (ADR 0018): it receives the C mirror of the frame
// (host/distimgui_draw_data.h) and writes a canonical digest of what a real renderer would draw to
// a file. The host computes the same digest from ImDrawData; equality proves the mirror loses
// nothing: vertices, indices, commands, clip rectangles, texture keys and texture pixel data.

#include "host/distimgui_renderer_plugin.h"
#include "sdk/distimgui_sdk.hpp"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{
struct State
{
    const distimgui_host_services* host;
    std::string output_path;
    uint32_t vertices;
    uint32_t indices;
    uint32_t commands;
    uint32_t textures;
};

State* g_state = nullptr;

struct Digest
{
    uint32_t hash;

    Digest()
        : hash(2166136261u)
    {
    }

    void u32(uint32_t value)
    {
        hash = (hash ^ value) * 16777619u;
    }
    void u64(uint64_t value)
    {
        u32(static_cast<uint32_t>(value & 0xFFFFFFFFu));
        u32(static_cast<uint32_t>(value >> 32));
    }
    void f32(float value)
    {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u32(bits);
    }
    void bytes(const void* data, size_t size)
    {
        const unsigned char* p = static_cast<const unsigned char*>(data);
        for (size_t i = 0; i < size; i++)
        {
            hash = (hash ^ p[i]) * 16777619u;
        }
    }
};

int32_t RendererInit(const distimgui_host_services* host, const void* native_params, void** out_state, const char** out_reason)
{
    if (host == nullptr || out_state == nullptr || native_params == nullptr)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "record renderer needs the host services and an output path";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    *out_state = nullptr;
    State* state = new State();
    state->host = host;
    state->output_path = static_cast<const char*>(native_params);
    state->vertices = 0;
    state->indices = 0;
    state->commands = 0;
    state->textures = 0;
    g_state = state;
    *out_state = state;
    return DISTIMGUI_PLUGIN_OK;
}

void RendererShutdown(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    g_state = nullptr;
    delete state;
}

void RendererNewFrame(void* /*state*/) {}

void RendererRenderDrawData(void* state_ptr, const distimgui_draw_data* draw_data)
{
    State* state = static_cast<State*>(state_ptr);
    if (state == nullptr || draw_data == nullptr)
    {
        return;
    }
    Digest digest;
    digest.u32(draw_data->list_count);
    digest.f32(draw_data->display_pos[0]);
    digest.f32(draw_data->display_pos[1]);
    digest.f32(draw_data->display_size[0]);
    digest.f32(draw_data->display_size[1]);
    digest.f32(draw_data->framebuffer_scale[0]);
    digest.f32(draw_data->framebuffer_scale[1]);

    uint32_t vertices = 0;
    uint32_t indices = 0;
    uint32_t commands = 0;
    for (uint32_t list_index = 0; list_index < draw_data->list_count; list_index++)
    {
        const distimgui_draw_list& list = draw_data->lists[list_index];
        digest.u32(list.vertex_count);
        digest.u32(list.index_count);
        digest.u32(list.index_size);
        digest.u32(list.cmd_count);
        for (uint32_t vertex = 0; vertex < list.vertex_count; vertex++)
        {
            const distimgui_draw_vert& v = list.verts[vertex];
            digest.f32(v.pos[0]);
            digest.f32(v.pos[1]);
            digest.f32(v.uv[0]);
            digest.f32(v.uv[1]);
            digest.u32(v.color);
        }
        for (uint32_t index = 0; index < list.index_count; index++)
        {
            const uint32_t value = list.index_size == DISTIMGUI_DRAW_INDEX_U16
                                     ? static_cast<uint32_t>(reinterpret_cast<const uint16_t*>(list.indices)[index])
                                     : reinterpret_cast<const uint32_t*>(list.indices)[index];
            digest.u32(value);
        }
        for (uint32_t command = 0; command < list.cmd_count; command++)
        {
            const distimgui_draw_cmd& c = list.cmds[command];
            digest.u32(c.elem_count);
            digest.u32(c.vtx_offset);
            digest.u32(c.idx_offset);
            for (int i = 0; i < 4; i++)
            {
                digest.f32(c.clip_rect[i]);
            }
            digest.u64(c.texture_key);
            digest.u32(c.has_callback);
        }
        vertices += list.vertex_count;
        indices += list.index_count;
        commands += list.cmd_count;
    }
    for (uint32_t texture = 0; texture < draw_data->texture_count; texture++)
    {
        const distimgui_texture_update& update = draw_data->textures[texture];
        digest.u32(update.status);
        digest.u32(update.format);
        digest.u32(update.width);
        digest.u32(update.height);
        digest.u32(update.pixels_size);
        digest.u64(update.key);
        if (update.pixels != nullptr && update.pixels_size != 0)
        {
            digest.bytes(update.pixels, update.pixels_size);
        }
    }
    state->vertices = vertices;
    state->indices = indices;
    state->commands = commands;
    state->textures = draw_data->texture_count;

    if (std::FILE* file = std::fopen(state->output_path.c_str(), "wb"))
    {
        std::fprintf(file, "%08x %u %u %u %u\n", digest.hash, vertices, indices, commands, draw_data->texture_count);
        std::fclose(file);
    }
    else if (state->host != nullptr)
    {
        state->host->log(state->host->user, 3, "record renderer: cannot write the output file", 43);
    }
}

const char* RendererManifest(void)
{
    static const std::string manifest = []()
    {
        distimgui::sdk::Manifest m("acme.renderer.record", "Record renderer (test double)", "0.1.0", "isolated");
        m.capability("renderer", "record").capability("textures", "true").requirement("pixel_format", "RGBA32,Alpha8");
        return m.json();
    }();
    return manifest.c_str();
}

const distimgui_renderer_plugin kExport = {
    sizeof(distimgui_renderer_plugin),
    DISTIMGUI_PLUGIN_ISOLATION_C_ABI,
    DISTIMGUI_HOST_SERVICES_VERSION,
    DISTIMGUI_HOST_SERVICES_VERSION,
    "acme.renderer.record",
    "Record renderer (test double)",
    "0.1.0",
#if defined(__clang__)
    "clang " __clang_version__,
#elif defined(__GNUC__)
    "gcc " __VERSION__,
#else
    "unknown",
#endif
    &RendererInit,
    &RendererShutdown,
    &RendererNewFrame,
    &RendererRenderDrawData,
    &RendererManifest,
};
}  // namespace

extern "C" DISTIMGUI_PLUGIN_API const distimgui_renderer_plugin* distimgui_renderer_export_v1(void)
{
    return &kExport;
}
