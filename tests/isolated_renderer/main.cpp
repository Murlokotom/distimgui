// Host side of the isolated renderer test (ADR 0018): the C mirror of the frame captured from
// ImDrawData must contain exactly what the host sees. The record renderer plugin, compiled without
// any Dear ImGui header, digests the mirror and writes the digest to a file; the host computes the
// same digest from ImDrawData and the texture list and compares.

#include "imgui.h"

#include "dist/distimgui_renderer_null.h"
#include "host/distimgui_draw_data.h"
#include "host/distimgui_host.h"
#include "host/distimgui_host_services.h"
#include "host/distimgui_renderer_plugin.h"
#include "loader/distimgui_loader.h"

#include <cstdio>
#include <cstring>

namespace
{
int g_failures = 0;

#define CHECK(condition, what)                                                   \
    do                                                                           \
    {                                                                            \
        if (!(condition))                                                        \
        {                                                                        \
            std::fprintf(stderr, "FAIL %s (%s:%d)\n", what, __FILE__, __LINE__); \
            g_failures++;                                                        \
        }                                                                        \
    } while (0)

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

/* The same digest as the record renderer computes, but taken directly from ImGui's structures. */
uint32_t HostDigest(ImDrawData* draw_data, uint32_t* out_textures)
{
    Digest digest;
    digest.u32(static_cast<uint32_t>(draw_data->CmdLists.Size));
    digest.f32(draw_data->DisplayPos.x);
    digest.f32(draw_data->DisplayPos.y);
    digest.f32(draw_data->DisplaySize.x);
    digest.f32(draw_data->DisplaySize.y);
    digest.f32(draw_data->FramebufferScale.x);
    digest.f32(draw_data->FramebufferScale.y);
    for (int list_index = 0; list_index < draw_data->CmdLists.Size; list_index++)
    {
        const ImDrawList* list = draw_data->CmdLists[list_index];
        digest.u32(static_cast<uint32_t>(list->VtxBuffer.Size));
        digest.u32(static_cast<uint32_t>(list->IdxBuffer.Size));
        digest.u32(static_cast<uint32_t>(sizeof(ImDrawIdx)));
        digest.u32(static_cast<uint32_t>(list->CmdBuffer.Size));
        for (int v = 0; v < list->VtxBuffer.Size; v++)
        {
            const ImDrawVert& vertex = list->VtxBuffer[v];
            digest.f32(vertex.pos.x);
            digest.f32(vertex.pos.y);
            digest.f32(vertex.uv.x);
            digest.f32(vertex.uv.y);
            digest.u32(vertex.col);
        }
        for (int i = 0; i < list->IdxBuffer.Size; i++)
        {
            digest.u32(static_cast<uint32_t>(list->IdxBuffer[i]));
        }
        for (int c = 0; c < list->CmdBuffer.Size; c++)
        {
            const ImDrawCmd& command = list->CmdBuffer[c];
            digest.u32(command.ElemCount);
            digest.u32(command.VtxOffset);
            digest.u32(command.IdxOffset);
            digest.f32(command.ClipRect.x);
            digest.f32(command.ClipRect.y);
            digest.f32(command.ClipRect.z);
            digest.f32(command.ClipRect.w);
            digest.u64(command.TexRef._TexData != nullptr ? static_cast<uint64_t>(reinterpret_cast<uintptr_t>(command.TexRef._TexData))
                                                          : static_cast<uint64_t>(command.TexRef._TexID));
            digest.u32(command.UserCallback != nullptr ? 1u : 0u);
        }
    }

    uint32_t textures = 0;
    const ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    for (int i = 0; i < platform_io.Textures.Size; i++)
    {
        ImTextureData* tex = platform_io.Textures[i];
        if (tex == nullptr || tex->Status == ImTextureStatus_OK)
        {
            continue;
        }
        uint32_t status = DISTIMGUI_TEXTURE_WANT_DESTROY;
        if (tex->Status == ImTextureStatus_WantCreate)
        {
            status = DISTIMGUI_TEXTURE_WANT_CREATE;
        }
        else if (tex->Status == ImTextureStatus_WantUpdates)
        {
            status = DISTIMGUI_TEXTURE_WANT_UPDATES;
        }
        const uint32_t format = tex->Format == ImTextureFormat_Alpha8 ? DISTIMGUI_TEXTURE_ALPHA8 : DISTIMGUI_TEXTURE_RGBA32;
        const uint32_t pixels_size = status == DISTIMGUI_TEXTURE_WANT_DESTROY ? 0u : static_cast<uint32_t>(tex->GetSizeInBytes());
        digest.u32(status);
        digest.u32(format);
        digest.u32(static_cast<uint32_t>(tex->Width));
        digest.u32(static_cast<uint32_t>(tex->Height));
        digest.u32(pixels_size);
        digest.u64(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(tex)));
        if (status != DISTIMGUI_TEXTURE_WANT_DESTROY && tex->Pixels != nullptr)
        {
            digest.bytes(tex->Pixels, pixels_size);
        }
        textures++;
    }
    if (out_textures != nullptr)
    {
        *out_textures = textures;
    }
    return digest.hash;
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: isolated_renderer_test <renderer-plugin> <output-file>\n");
        return 2;
    }
    const char* plugin_path = argv[1];
    const char* output_path = argv[2];

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(400.0f, 300.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    io.AddMousePosEvent(-3.402823466e+38F, -3.402823466e+38F);
    distimgui_null_init();

    distimgui_render_caps caps = {};
    caps.struct_size = sizeof(caps);
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "null");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    distimgui_host_services_set_render_caps(&caps);
    const distimgui_host_services* services = distimgui_host_services_instance();

    // A user texture created through the host services, so the frame carries a user texture update.
    unsigned char pixels[4 * 4 * 4];
    for (int i = 0; i < 4 * 4; i++)
    {
        pixels[i * 4 + 0] = 200;
        pixels[i * 4 + 1] = 80;
        pixels[i * 4 + 2] = 40;
        pixels[i * 4 + 3] = 255;
    }
    distimgui_texture_desc desc = {};
    desc.struct_size = sizeof(desc);
    desc.width = 4;
    desc.height = 4;
    desc.format = DISTIMGUI_TEXTURE_RGBA32;
    desc.pixels = pixels;
    desc.pixels_size = sizeof(pixels);
    distimgui_texture_id texture = 0;
    CHECK(services->texture_create(services->user, &desc, &texture) == 0 && texture != 0, "user texture created");

    distimgui_renderer_plugin_handle* renderer = distimgui_loader_renderer_plugin_open(plugin_path);
    CHECK(renderer != nullptr, distimgui_loader_error());
    if (renderer == nullptr)
    {
        std::fprintf(stderr, "cannot open %s: %s\n", plugin_path, distimgui_loader_error());
        return 1;
    }
    const char* manifest = distimgui_loader_renderer_plugin_manifest(renderer);
    CHECK(manifest != nullptr && std::strstr(manifest, "\"acme.renderer.record\"") != nullptr, "renderer manifest");
    const char* reason = nullptr;
    const int32_t code = distimgui_loader_renderer_plugin_init(renderer, services, output_path, &reason);
    CHECK(code == DISTIMGUI_PLUGIN_OK, reason != nullptr && reason[0] != '\0' ? reason : "renderer init");

    uint32_t host_hash = 0;
    uint32_t host_textures = 0;
    uint32_t first_frame_textures = 0;
    for (int frame = 0; frame < 4; frame++)
    {
        distimgui_null_new_frame();
        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(300.0f, 220.0f), ImGuiCond_Always);
        ImGui::NewFrame();
        ImGui::Begin("renderer mirror");
        ImGui::TextUnformatted("a frame for the isolated renderer");
        ImGui::Button("button");
        services->draw_image(services->user, texture, 20.0f, 80.0f, 100.0f, 160.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
        ImGui::End();
        ImGui::Render();

        ImDrawData* draw_data = ImGui::GetDrawData();
        distimgui_draw_data mirror = {};
        mirror.struct_size = sizeof(mirror);
        CHECK(distimgui_host_services_capture_frame(&mirror) == 0, "capture frame");
        CHECK(mirror.list_count == static_cast<uint32_t>(draw_data->CmdLists.Size), "list count matches");
        CHECK(mirror.display_size[0] == draw_data->DisplaySize.x, "display size matches");
        if (frame == 0)
        {
            // First frame: the font atlas and the user texture both ask to be created.
            CHECK(mirror.textures != nullptr && mirror.texture_count >= 1u, "first frame carries texture updates");
            first_frame_textures = mirror.texture_count;
        }

        host_hash = HostDigest(draw_data, &host_textures);
        distimgui_loader_renderer_plugin_render_draw_data(renderer, &mirror);

        // The plugin read the mirror; now let the null renderer mark the textures as done.
        distimgui_null_render_draw_data(draw_data);
        distimgui_host_services_poll();
    }

    uint32_t plugin_hash = 0;
    uint32_t vertices = 0;
    uint32_t indices = 0;
    uint32_t commands = 0;
    uint32_t textures = 0;
    std::FILE* file = std::fopen(output_path, "rb");
    CHECK(file != nullptr, "the renderer wrote its digest");
    if (file != nullptr)
    {
        CHECK(std::fscanf(file, "%x %u %u %u %u", &plugin_hash, &vertices, &indices, &commands, &textures) == 5, "digest format");
        std::fclose(file);
    }
    std::printf("frame: %u vertices, %u indices, %u commands; first-frame texture updates: %u\n", vertices, indices, commands, first_frame_textures);
    std::printf("digest: host %08x plugin %08x\n", host_hash, plugin_hash);
    CHECK(vertices > 0 && commands > 0, "the frame has geometry");
    CHECK(first_frame_textures >= 2u, "font atlas and user texture are both in the updates");
    CHECK(plugin_hash == host_hash, "the C mirror carries exactly the host's draw data");

    distimgui_loader_renderer_plugin_close(renderer);
    distimgui_host_services_reset();
    distimgui_null_shutdown();
    ImGui::DestroyContext();

    if (g_failures != 0)
    {
        std::fprintf(stderr, "isolated renderer: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("isolated renderer: ok\n");
    return 0;
}
