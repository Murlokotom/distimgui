// Host services version 5: input snapshot, clipboard, mesh drawing and the UI tunnel.

#include "imgui.h"
#include "imgui_internal.h"

#include "dist/distimgui_renderer_null.h"
#include "dist/distimgui_texture.h"
#include "host/distimgui_host.h"
#include "host/distimgui_host_services.h"
#include "host/distimgui_ui_tunnel.h"
#include "renderer/distimgui_renderer_caps.h"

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

void BeginFrame()
{
    distimgui_null_new_frame();
    ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(300.0f, 200.0f), ImGuiCond_Always);
    ImGui::NewFrame();
    ImGui::Begin("v4");
}

void EndFrame()
{
    ImGui::End();
    ImGui::Render();
    distimgui_null_render_draw_data(ImGui::GetDrawData());
    distimgui_host_services_poll();
}
}  // namespace

int main()
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(400.0f, 300.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    io.ConfigInputTrickleEventQueue = false;
    io.AddMousePosEvent(-3.402823466e+38F, -3.402823466e+38F);
    distimgui_null_init();

    distimgui_render_caps caps = {};
    CHECK(distimgui_renderer_caps(&caps) == 0, "null renderer caps");
    distimgui_host_services_set_render_caps(&caps);
    const distimgui_host_services* services = distimgui_host_services_instance();
    CHECK(services->version == 7u, "services version 7");
    CHECK(services->ui != nullptr && services->ui->struct_size == sizeof(distimgui_ui_tunnel) && services->ui->version == DISTIMGUI_UI_TUNNEL_VERSION,
          "UI tunnel v6 attached");
    CHECK(services->plugin_open != nullptr && services->plugin_call != nullptr && services->plugin_describe != nullptr, "v6 module host present");
    CHECK(services->imgui_context == static_cast<void*>(ImGui::GetCurrentContext()), "v7 exposes the one ImGui context");
    CHECK(services->imgui_function_table != nullptr && services->imgui_abi != nullptr && services->imgui_bind_context != nullptr,
          "v7 trusted ImGui table, ABI and bind function present");
    CHECK(services->imgui_bind_context(services->user, services->imgui_context) == 0, "bind accepts the host context");
    int foreign_context = 0;
    CHECK(services->imgui_bind_context(services->user, &foreign_context) != 0, "bind rejects a foreign context");
    CHECK(services->io_get_state != nullptr && services->draw_mesh != nullptr && services->io_get_clipboard != nullptr &&
              services->io_set_clipboard != nullptr,
          "version 4 entries are present");

    // Input snapshot: mouse, keys and focus.
    io.AddMousePosEvent(50.0f, 60.0f);
    io.AddMouseButtonEvent(0, true);
    io.AddKeyEvent(ImGuiKey_A, true);
    BeginFrame();
    distimgui_input_state state;
    std::memset(&state, 0, sizeof(state));
    state.struct_size = sizeof(state);
    services->io_get_state(services->user, &state);
    CHECK(state.struct_size == sizeof(state), "state struct size");
    CHECK(state.has_mouse != 0 && state.mouse_x > 49.0f && state.mouse_x < 51.0f && state.mouse_y > 59.0f && state.mouse_y < 61.0f,
          "mouse position in the snapshot");
    CHECK(state.mouse_down[0] != 0, "mouse button in the snapshot");
    CHECK(state.key_down[ImGuiKey_A - DISTIMGUI_INPUT_KEY_BASE] != 0, "key A down in the snapshot");
    CHECK(state.key_down[ImGuiKey_B - DISTIMGUI_INPUT_KEY_BASE] == 0, "key B up in the snapshot");
    CHECK(state.display_size[0] == io.DisplaySize.x && state.display_size[1] == io.DisplaySize.y, "display size in the snapshot");
    CHECK(state.delta_time > 0.0f, "delta time in the snapshot");
    CHECK(state.focused != 0, "window focus in the snapshot");
    EndFrame();

    // Input snapshot: text queued this frame.
    io.AddInputCharactersUTF8("hi");
    BeginFrame();
    services->io_get_state(services->user, &state);
    CHECK(state.text_length == 2u && std::strcmp(state.text, "hi") == 0, "queued text in the snapshot");
    CHECK(state.key_down[ImGuiKey_A - DISTIMGUI_INPUT_KEY_BASE] != 0, "key A still down");
    EndFrame();

    // Clipboard round-trip through the host.
    services->io_set_clipboard(services->user, "clipboard text");
    char clip[64];
    const uint32_t clip_length = services->io_get_clipboard(services->user, clip, sizeof(clip));
    CHECK(clip_length == 14u && std::strcmp(clip, "clipboard text") == 0, "clipboard get");
    CHECK(std::strcmp(ImGui::GetClipboardText(), "clipboard text") == 0, "host clipboard updated");
    CHECK(services->io_get_clipboard(services->user, nullptr, 0) == 14u, "clipboard length query");

    // Driver-independent texture formats and CPU conversion.
    CHECK((caps.pixel_formats & DISTIMGUI_TEXTURE_ALL_FORMATS) == DISTIMGUI_TEXTURE_ALL_FORMATS, "null renderer advertises every texture format");
    {
        // 2x1 RGBA8 -> BGRA8, RGB8, GRAY8, RGBA32F, RGBA16 and back.
        const unsigned char rgba[8] = {10, 20, 30, 255, 200, 100, 50, 128};
        unsigned char bgra[8] = {};
        unsigned char rgb[6] = {};
        unsigned char gray[2] = {};
        float rgba_f[8] = {};
        unsigned short rgba_16[8] = {};
        unsigned char back[8] = {};
        CHECK(distimgui_texture_convert(rgba, 2u, 1u, DISTIMGUI_TEXTURE_RGBA8, bgra, sizeof(bgra), DISTIMGUI_TEXTURE_BGRA8) == 0,
              "convert RGBA8 to BGRA8");
        CHECK(bgra[0] == 30u && bgra[1] == 20u && bgra[2] == 10u && bgra[3] == 255u, "BGRA8 channel order");
        CHECK(distimgui_texture_convert(rgba, 2u, 1u, DISTIMGUI_TEXTURE_RGBA8, rgb, sizeof(rgb), DISTIMGUI_TEXTURE_RGB8) == 0,
              "convert RGBA8 to RGB8");
        CHECK(rgb[3] == 200u && rgb[4] == 100u && rgb[5] == 50u, "RGB8 drops alpha");
        CHECK(distimgui_texture_convert(rgba, 2u, 1u, DISTIMGUI_TEXTURE_RGBA8, gray, sizeof(gray), DISTIMGUI_TEXTURE_GRAY8) == 0,
              "convert RGBA8 to GRAY8");
        CHECK(distimgui_texture_convert(rgba, 2u, 1u, DISTIMGUI_TEXTURE_RGBA8, rgba_f, sizeof(rgba_f), DISTIMGUI_TEXTURE_RGBA32F) == 0,
              "convert RGBA8 to RGBA32F");
        CHECK(distimgui_texture_convert(rgba_f, 2u, 1u, DISTIMGUI_TEXTURE_RGBA32F, rgba_16, sizeof(rgba_16), DISTIMGUI_TEXTURE_RGBA16) == 0,
              "convert RGBA32F to RGBA16");
        CHECK(distimgui_texture_convert(rgba_16, 2u, 1u, DISTIMGUI_TEXTURE_RGBA16, back, sizeof(back), DISTIMGUI_TEXTURE_RGBA8) == 0,
              "convert RGBA16 back to RGBA8");
        CHECK(back[0] == rgba[0] && back[1] == rgba[1] && back[2] == rgba[2] && back[3] == rgba[3], "round trip preserves RGBA8 pixels");
        CHECK(distimgui_texture_convert(rgba, 2u, 1u, 0x80000000u, back, sizeof(back), DISTIMGUI_TEXTURE_RGBA8) == 2, "unknown format is rejected");
        CHECK(distimgui_texture_convert(rgba, 2u, 1u, DISTIMGUI_TEXTURE_RGBA8, back, 4u, DISTIMGUI_TEXTURE_RGBA8) == 3,
              "small destination is rejected");
    }

    // Mesh drawing: a 2x2 texture and a quad appended to the host's draw list.
    const unsigned char pixels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
    distimgui_texture_desc desc = {};
    desc.struct_size = sizeof(desc);
    desc.width = 2;
    desc.height = 2;
    desc.format = DISTIMGUI_TEXTURE_RGBA32;
    desc.pixels = pixels;
    desc.pixels_size = sizeof(pixels);
    distimgui_texture_id texture = 0;
    CHECK(services->texture_create(services->user, &desc, &texture) == 0 && texture != 0, "mesh texture created");

    distimgui_mesh_vertex verts[4] = {
        {{20.0f, 20.0f}, {0.0f, 0.0f}, 0xFFFFFFFFu},
        {{120.0f, 20.0f}, {1.0f, 0.0f}, 0xFFFFFFFFu},
        {{120.0f, 90.0f}, {1.0f, 1.0f}, 0xFFFFFFFFu},
        {{20.0f, 90.0f}, {0.0f, 1.0f}, 0xFFFFFFFFu},
    };
    const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    const float clip_rect[4] = {0.0f, 0.0f, 400.0f, 300.0f};

    BeginFrame();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const int vtx_before = draw->VtxBuffer.Size;
    const int idx_before = draw->IdxBuffer.Size;
    CHECK(services->draw_mesh(services->user, verts, 4u, indices, 6u, texture, clip_rect) == 0, "draw_mesh succeeds");
    CHECK(draw->VtxBuffer.Size == vtx_before + 4, "four vertices appended");
    CHECK(draw->IdxBuffer.Size == idx_before + 6, "six indices appended");
    const uint32_t bad_indices[3] = {0, 1, 9};
    CHECK(services->draw_mesh(services->user, verts, 4u, bad_indices, 3u, texture, clip_rect) != 0, "out-of-range index rejected");
    CHECK(services->draw_mesh(services->user, verts, 4u, indices, 5u, texture, clip_rect) != 0, "non-triangle index count rejected");
    // Drawing after the mesh must keep working: the host's command state was restored.
    ImGui::TextUnformatted("after mesh");
    EndFrame();
    CHECK(ImGui::GetDrawData()->TotalVtxCount >= 4, "mesh reached the draw data");

    services->texture_destroy(services->user, texture);
    distimgui_host_services_poll();
    distimgui_host_services_reset();
    distimgui_null_shutdown();
    ImGui::DestroyContext();

    if (g_failures != 0)
    {
        std::fprintf(stderr, "host services v5: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("host services v5: ok\n");
    return 0;
}
