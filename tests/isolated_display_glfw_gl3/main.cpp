// Host side of the isolated display plugin test (ADR 0018, stage D). The host has no GLFW and no
// OpenGL link at all: the plugin owns the window, the context, the input and the renderer. The host
// drives the frame protocol, feeds the C frame mirror and checks:
//   - the window size reaches ImGui through io_set_display_size;
//   - input services reach ImGui::GetIO();
//   - texture updates are consumed by the plugin (textures_processed) and do not repeat;
//   - the plugin imports no host library.

#include "imgui.h"

#include "host/distimgui_display_plugin.h"
#include "host/distimgui_draw_data.h"
#include "host/distimgui_host.h"
#include "host/distimgui_host_services.h"
#include "loader/distimgui_loader.h"
#include "sdk/distimgui_manifest.hpp"

#include <cmath>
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

distimgui_texture_id CreateBadgeTexture()
{
    unsigned char pixels[2 * 2 * 4] = {220, 120, 40, 255, 40, 120, 220, 255, 40, 120, 220, 255, 220, 120, 40, 255};
    distimgui_texture_desc desc = {};
    desc.struct_size = sizeof(desc);
    desc.width = 2;
    desc.height = 2;
    desc.format = DISTIMGUI_TEXTURE_RGBA32;
    desc.pixels = pixels;
    desc.pixels_size = sizeof(pixels);
    distimgui_texture_id id = 0;
    const distimgui_host_services* services = distimgui_host_services_instance();
    CHECK(services->texture_create(services->user, &desc, &id) == 0 && id != 0, "badge texture created");
    return id;
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: isolated_display_glfw_gl3_test <display-plugin>\n");
        return 2;
    }

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    // An isolated display/renderer cannot touch ImGuiIO: the application announces the texture system.
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

    distimgui_render_caps caps = {};
    caps.struct_size = sizeof(caps);
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "opengl3");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    distimgui_host_services_set_render_caps(&caps);
    const distimgui_host_services* services = distimgui_host_services_instance();

    distimgui_display_plugin_handle* display = distimgui_loader_display_plugin_open(argv[1]);
    CHECK(display != nullptr, distimgui_loader_error());
    if (display == nullptr)
    {
        std::fprintf(stderr, "cannot open %s: %s\n", argv[1], distimgui_loader_error());
        return 1;
    }
    const char* manifest = distimgui_loader_display_plugin_manifest(display);
    distimgui::manifest::Document document;
    std::string parse_error;
    CHECK(distimgui::manifest::parse(manifest, document, &parse_error), parse_error.c_str());
    CHECK(document.module_id == "acme.display.glfw.gl3", "manifest module id");
    CHECK(document.isolation == "c-abi", "manifest isolation");
    CHECK(document.services_min == 2 && document.services_max == 3, "manifest service range");
    const std::string* input = document.capability("input");
    CHECK(input != nullptr && input->find("keyboard") != std::string::npos, "manifest lists input");

    distimgui_display_plugin_desc desc = {};
    desc.struct_size = sizeof(desc);
    desc.width = 320;
    desc.height = 240;
    desc.title = "isolated display";
    desc.visible = 0;
    const char* reason = nullptr;
    const int32_t code = distimgui_loader_display_plugin_init(display, services, &desc, &reason);
    CHECK(code == DISTIMGUI_PLUGIN_OK, reason != nullptr && reason[0] != '\0' ? reason : "display init");
    if (code != DISTIMGUI_PLUGIN_OK)
    {
        std::fprintf(stderr, "display init failed: %s\n", reason != nullptr ? reason : "(no reason)");
        return 1;
    }

    int32_t width = 0;
    int32_t height = 0;
    distimgui_loader_display_plugin_size(display, &width, &height);
    CHECK(width == 320 && height == 240, "display size is 320x240");
    std::printf("display: %dx%d\n", static_cast<int>(width), static_cast<int>(height));

    const distimgui_texture_id texture = CreateBadgeTexture();
    uint32_t first_frame_textures = 0;
    uint32_t second_frame_textures = 0;

    for (int frame = 0; frame < 6; frame++)
    {
        if (distimgui_loader_display_plugin_begin_frame(display) != 0)
        {
            CHECK(false, "begin_frame asked to close a hidden window");
            break;
        }
        CHECK(std::fabs(io.DisplaySize.x - 320.0f) < 0.5f && std::fabs(io.DisplaySize.y - 240.0f) < 0.5f,
              "the plugin set DisplaySize through io_set_display_size");
        CHECK(std::fabs(io.DisplayFramebufferScale.x - 1.0f) < 0.01f && std::fabs(io.DisplayFramebufferScale.y - 1.0f) < 0.01f,
              "the plugin set DisplayFramebufferScale through io_set_framebuffer_scale");
        if (frame == 0)
        {
            // Input services: the host receives what a display plugin feeds.
            services->io_add_mouse_pos(services->user, 123.0f, 77.0f);
            CHECK(services->key_from_name(services->user, "A") != 0, "key_from_name A");
            CHECK(services->key_from_name(services->user, "Enter") != 0, "key_from_name Enter");
            CHECK(services->key_from_name(services->user, "F5") != 0, "key_from_name F5");
            CHECK(services->key_from_name(services->user, "NoSuchKey") == 0, "key_from_name unknown");
        }

        ImGui::NewFrame();
        if (frame == 0)
        {
            CHECK(std::fabs(io.MousePos.x - 123.0f) < 0.5f && std::fabs(io.MousePos.y - 77.0f) < 0.5f, "mouse position reaches ImGui");
        }
        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(280.0f, 180.0f), ImGuiCond_Always);
        ImGui::Begin("isolated display");
        ImGui::TextUnformatted("isolated display plugin");
        ImGui::Button("button");
        services->draw_rect_filled(services->user, 20.0f, 90.0f, 120.0f, 140.0f, 0x8040C0FFu, 4.0f);
        services->draw_image(services->user, texture, 140.0f, 90.0f, 240.0f, 150.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
        ImGui::End();
        ImGui::Render();

        distimgui_draw_data mirror = {};
        mirror.struct_size = sizeof(mirror);
        CHECK(distimgui_host_services_capture_frame(&mirror) == 0, "capture frame");
        CHECK(mirror.list_count >= 1u && mirror.lists != nullptr, "frame has draw lists");
        if (frame == 0)
        {
            first_frame_textures = mirror.texture_count;
        }
        else if (frame == 1)
        {
            second_frame_textures = mirror.texture_count;
        }
        distimgui_loader_display_plugin_present(display, &mirror);
        distimgui_host_services_poll();
    }

    std::printf("texture updates: frame 0 = %u, frame 1 = %u\n", first_frame_textures, second_frame_textures);
    CHECK(first_frame_textures >= 2u, "first frame carries font atlas and user texture updates");
    CHECK(second_frame_textures == 0u, "the display plugin reported the textures as processed");

    distimgui_loader_display_plugin_close(display);
    distimgui_host_services_reset();
    ImGui::DestroyContext();

    if (g_failures != 0)
    {
        std::fprintf(stderr, "isolated display: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("isolated display: ok\n");
    return 0;
}
