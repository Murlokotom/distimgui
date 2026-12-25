// Host side of the broker display test (ADR 0018, stage E-2): the display plugin runs in the broker
// process. The host links neither GLFW nor OpenGL: it gets input through the broker, renders Dear
// ImGui and ships the frame back through shared memory.

#include "imgui.h"

#include "host/distimgui_broker.h"
#include "host/distimgui_draw_data.h"
#include "host/distimgui_host.h"
#include "host/distimgui_host_services.h"

#include <windows.h>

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
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: broker_display_test <broker-exe> <display-plugin>\n");
        return 2;
    }

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

    distimgui_render_caps caps = {};
    caps.struct_size = sizeof(caps);
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "opengl3");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    caps.flags = DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES;
    distimgui_host_services_set_render_caps(&caps);
    const distimgui_host_services* services = distimgui_host_services_instance();

    unsigned char pixels[2 * 2 * 4] = {220, 120, 40, 255, 40, 120, 220, 255, 40, 120, 220, 255, 220, 120, 40, 255};
    distimgui_texture_desc desc = {};
    desc.struct_size = sizeof(desc);
    desc.width = 2;
    desc.height = 2;
    desc.format = DISTIMGUI_TEXTURE_RGBA32;
    desc.pixels = pixels;
    desc.pixels_size = sizeof(pixels);
    distimgui_texture_id texture = 0;
    CHECK(services->texture_create(services->user, &desc, &texture) == 0 && texture != 0, "badge texture");

    const char* reason = nullptr;
    distimgui_broker* broker = distimgui_broker_start_display(argv[1], argv[2], &caps, 320, 240, "broker display", 0, &reason);
    CHECK(broker != nullptr, reason != nullptr && reason[0] != '\0' ? reason : "broker start");
    if (broker == nullptr)
    {
        std::fprintf(stderr, "broker display start failed: %s\n", reason != nullptr ? reason : "(no reason)");
        return 1;
    }
    std::printf(
        "broker: process %u (host %u)\n", static_cast<unsigned>(distimgui_broker_process_id(broker)), static_cast<unsigned>(GetCurrentProcessId()));
    CHECK(distimgui_broker_process_id(broker) != GetCurrentProcessId(), "the display runs in another process");

    uint32_t first_frame_textures = 0;
    uint32_t second_frame_textures = 0;
    int presented = 0;
    for (int frame = 0; frame < 6; frame++)
    {
        if (distimgui_broker_begin_frame(broker) != 0)
        {
            CHECK(false, "begin_frame asked to close a hidden window");
            break;
        }
        CHECK(std::fabs(io.DisplaySize.x - 320.0f) < 0.5f && std::fabs(io.DisplaySize.y - 240.0f) < 0.5f, "the display size arrived from the broker");
        CHECK(std::fabs(io.DisplayFramebufferScale.x - 1.0f) < 0.01f && std::fabs(io.DisplayFramebufferScale.y - 1.0f) < 0.01f,
              "the framebuffer scale arrived from the broker");

        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(280.0f, 180.0f), ImGuiCond_Always);
        ImGui::Begin("broker display");
        ImGui::TextUnformatted("display plugin in the broker");
        ImGui::Button("button");
        services->draw_rect_filled(services->user, 20.0f, 90.0f, 120.0f, 140.0f, 0x8040C0FFu, 4.0f);
        services->draw_image(services->user, texture, 140.0f, 90.0f, 240.0f, 150.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
        ImGui::End();
        ImGui::Render();

        distimgui_draw_data mirror = {};
        mirror.struct_size = sizeof(mirror);
        CHECK(distimgui_host_services_capture_frame(&mirror) == 0, "capture frame");
        CHECK(mirror.list_count >= 1u, "frame has draw lists");
        if (frame == 0)
        {
            first_frame_textures = mirror.texture_count;
        }
        else if (frame == 1)
        {
            second_frame_textures = mirror.texture_count;
        }
        const int32_t status = distimgui_broker_present(broker);
        CHECK(status == 0, "the broker presented the frame");
        if (status == 0)
        {
            presented++;
        }
        distimgui_host_services_poll();
    }

    std::printf("texture updates: frame 0 = %u, frame 1 = %u; frames presented %d\n", first_frame_textures, second_frame_textures, presented);
    CHECK(first_frame_textures >= 2u, "first frame carries font atlas and user texture updates");
    CHECK(second_frame_textures == 0u, "the host reported the textures processed after present");
    CHECK(presented == 6, "all frames reached the broker display");

    // E-3: kill the broker process; the host survives, notices, restarts a fresh display and the
    // fresh renderer receives every texture again.
    const uint32_t pid = distimgui_broker_process_id(broker);
    HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
    CHECK(process != nullptr, "open the broker process");
    if (process != nullptr)
    {
        TerminateProcess(process, 9);
        WaitForSingleObject(process, 5000);
        CloseHandle(process);
    }
    CHECK(distimgui_broker_alive(broker) == 0, "the host notices the dead display broker");
    CHECK(distimgui_broker_begin_frame(broker) != 0, "a dead display broker asks the host to close");
    CHECK(distimgui_broker_present(broker) != 0, "present fails while the broker is dead");
    CHECK(distimgui_broker_restart(broker) == 0, "display broker restart");
    CHECK(distimgui_broker_alive(broker) == 1, "display broker alive after restart");
    std::printf("restarted: process %u\n", static_cast<unsigned>(distimgui_broker_process_id(broker)));

    uint32_t restarted_textures = 0;
    int restarted_presented = 0;
    for (int frame = 0; frame < 3; frame++)
    {
        CHECK(distimgui_broker_begin_frame(broker) == 0, "begin_frame after restart");
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(280.0f, 180.0f), ImGuiCond_Always);
        ImGui::Begin("broker display");
        ImGui::TextUnformatted("display plugin in the broker");
        ImGui::Button("button");
        services->draw_image(services->user, texture, 140.0f, 90.0f, 240.0f, 150.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
        ImGui::End();
        ImGui::Render();
        distimgui_draw_data mirror = {};
        mirror.struct_size = sizeof(mirror);
        CHECK(distimgui_host_services_capture_frame(&mirror) == 0, "capture frame after restart");
        if (frame == 0)
        {
            restarted_textures = mirror.texture_count;
        }
        const int32_t status = distimgui_broker_present(broker);
        CHECK(status == 0, "the restarted broker presented the frame");
        if (status == 0)
        {
            restarted_presented++;
        }
        distimgui_host_services_poll();
    }
    std::printf("after restart: texture updates frame 0 = %u, frames presented %d\n", restarted_textures, restarted_presented);
    CHECK(restarted_textures >= 2u, "the fresh renderer receives the textures again");
    CHECK(restarted_presented == 3, "all frames after restart reached the display");

    distimgui_broker_stop(broker);
    distimgui_host_services_reset();
    ImGui::DestroyContext();

    if (g_failures != 0)
    {
        std::fprintf(stderr, "broker display: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("broker display: ok\n");
    return 0;
}
