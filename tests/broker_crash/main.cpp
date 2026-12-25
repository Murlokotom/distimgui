// Host side of the broker crash test (ADR 0018, stage E-3): killing the broker process must not hang
// or crash the host. The call returns the DEAD status at once; restart() brings a fresh broker up
// and the gauge drawn through it hashes identically to the host's own gauge again.

#include "imgui.h"

#include "dist/distimgui_renderer_null.h"
#include "host/distimgui_broker.h"
#include "host/distimgui_host_services.h"
#include "renderer/distimgui_renderer_caps.h"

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

const float kValue = 0.62f;
const float kSize[2] = {180.0f, 100.0f};
const float kColor[4] = {0.9f, 0.45f, 0.2f, 1.0f};

void DrawReferenceGauge()
{
    float fraction = kValue;
    fraction = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);
    float color[4];
    for (int i = 0; i < 4; i++)
    {
        color[i] = kColor[i] < 0.0f ? 0.0f : (kColor[i] > 1.0f ? 1.0f : kColor[i]);
    }
    const float size_x = kSize[0];
    const float size_y = kSize[1];
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float center_x = origin.x + size_x * 0.5f;
    const float center_y = origin.y + size_y * 0.85f;
    const float radius = (size_x < size_y * 1.6f ? size_x : size_y * 1.6f) * 0.45f;

    ImGui::InvisibleButton("gauge", ImVec2(size_x, size_y));
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImU32 track = ImGui::GetColorU32(ImVec4(0.18f, 0.18f, 0.20f, 1.0f));
    const ImU32 needle = ImGui::GetColorU32(ImVec4(color[0], color[1], color[2], color[3]));
    const ImU32 text_color = ImGui::GetColorU32(ImVec4(0.85f, 0.85f, 0.88f, 1.0f));

    const float start = 3.14159265f;
    const float angle = start + 3.14159265f * fraction;
    draw->PathArcTo(ImVec2(center_x, center_y), radius, start, 2.0f * 3.14159265f, 32);
    draw->PathStroke(track, 0, 6.0f);
    draw->PathArcTo(ImVec2(center_x, center_y), radius, start, angle, 32);
    draw->PathStroke(needle, 0, 6.0f);

    const float tip_x = center_x + static_cast<float>(std::cos(static_cast<double>(angle))) * radius;
    const float tip_y = center_y + static_cast<float>(std::sin(static_cast<double>(angle))) * radius;
    draw->AddLine(ImVec2(center_x, center_y), ImVec2(tip_x, tip_y), needle, 2.0f);
    draw->AddCircleFilled(ImVec2(center_x, center_y), 4.0f, needle, 12);

    const ImVec2 text_size = ImGui::CalcTextSize("gauge");
    draw->AddText(ImVec2(center_x - text_size.x * 0.5f, center_y + 6.0f), text_color, "gauge");
}

int32_t CallBrokerGauge(distimgui_broker* broker)
{
    const char* label = "gauge";
    float value = kValue;
    float size[2] = {kSize[0], kSize[1]};
    float color[4] = {kColor[0], kColor[1], kColor[2], kColor[3]};
    distimgui_arg args[4] = {};
    args[0].kind = DISTIMGUI_ARG_STR;
    args[0].value = const_cast<char*>(label);
    args[1].kind = DISTIMGUI_ARG_FLOAT;
    args[1].value = &value;
    args[2].kind = DISTIMGUI_ARG_VEC2;
    args[2].value = size;
    args[2].count = 2;
    args[3].kind = DISTIMGUI_ARG_VEC4;
    args[3].value = color;
    args[3].count = 4;
    int32_t clicked = 0;
    return distimgui_broker_call(broker, "acme", "Gauge", args, 4, &clicked);
}

uint32_t HashGeometry(ImDrawData* draw_data)
{
    uint32_t hash = 2166136261u;
    for (int list_index = 0; list_index < draw_data->CmdLists.Size; list_index++)
    {
        const ImDrawList* list = draw_data->CmdLists[list_index];
        for (int vertex_index = 0; vertex_index < list->VtxBuffer.Size; vertex_index++)
        {
            const ImDrawVert& vertex = list->VtxBuffer[vertex_index];
            const float values[4] = {vertex.pos.x, vertex.pos.y, vertex.uv.x, vertex.uv.y};
            const unsigned char* bytes = reinterpret_cast<const unsigned char*>(values);
            for (size_t i = 0; i < sizeof(values); i++)
            {
                hash = (hash ^ bytes[i]) * 16777619u;
            }
            hash = (hash ^ vertex.col) * 16777619u;
        }
        for (int index_index = 0; index_index < list->IdxBuffer.Size; index_index++)
        {
            hash = (hash ^ static_cast<uint16_t>(list->IdxBuffer[index_index])) * 16777619u;
        }
        for (int command_index = 0; command_index < list->CmdBuffer.Size; command_index++)
        {
            hash = (hash ^ list->CmdBuffer[command_index].ElemCount) * 16777619u;
        }
    }
    return hash;
}

/* Runs one frame and returns the geometry hash; mode 0 = reference, 1 = broker call. */
uint32_t Frame(distimgui_broker* broker, int mode, int32_t* status)
{
    distimgui_null_new_frame();
    ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(300.0f, 220.0f), ImGuiCond_Always);
    ImGui::NewFrame();
    ImGui::Begin("broker crash");
    if (mode == 0)
    {
        DrawReferenceGauge();
    }
    else
    {
        const int32_t result = CallBrokerGauge(broker);
        if (status != nullptr)
        {
            *status = result;
        }
    }
    ImGui::End();
    ImGui::Render();
    ImDrawData* draw_data = ImGui::GetDrawData();
    distimgui_null_render_draw_data(draw_data);
    distimgui_host_services_poll();
    return HashGeometry(draw_data);
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: broker_crash_test <broker-exe> <gauge-plugin>\n");
        return 2;
    }

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(420.0f, 320.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    io.AddMousePosEvent(-3.402823466e+38F, -3.402823466e+38F);
    distimgui_null_init();

    distimgui_render_caps caps = {};
    CHECK(distimgui_renderer_caps(&caps) == 0, "null renderer caps");
    distimgui_host_services_set_render_caps(&caps);

    const char* reason = nullptr;
    distimgui_broker* broker = distimgui_broker_start(argv[1], argv[2], &caps, &reason);
    CHECK(broker != nullptr, reason != nullptr && reason[0] != '\0' ? reason : "broker start");
    if (broker == nullptr)
    {
        return 1;
    }
    CHECK(distimgui_broker_alive(broker) == 1, "broker is alive after start");

    uint32_t reference_hash = 0;
    for (int frame = 0; frame < 8; frame++)
    {
        reference_hash = Frame(broker, 0, nullptr);
    }

    int32_t status = 0;
    uint32_t before_crash = 0;
    for (int frame = 0; frame < 8; frame++)
    {
        before_crash = Frame(broker, 1, &status);
    }
    CHECK(status == 0, "gauge call before the crash");
    std::printf("before crash: reference %08x broker %08x\n", reference_hash, before_crash);

    // Kill the broker process behind its back.
    const uint32_t pid = distimgui_broker_process_id(broker);
    HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
    CHECK(process != nullptr, "open the broker process");
    if (process != nullptr)
    {
        TerminateProcess(process, 9);
        WaitForSingleObject(process, 5000);
        CloseHandle(process);
    }
    CHECK(distimgui_broker_alive(broker) == 0, "the host notices the dead broker");

    const ULONGLONG start_time = GetTickCount64();
    status = 0;
    Frame(broker, 1, &status);
    const ULONGLONG elapsed = GetTickCount64() - start_time;
    std::printf("after kill: status %d in %llu ms\n", static_cast<int>(status), static_cast<unsigned long long>(elapsed));
    CHECK(status == DISTIMGUI_BROKER_STATUS_DEAD, "the call reports the dead broker");
    CHECK(elapsed < 3000, "the call returns at once, not after the timeout");

    // Restart: a fresh broker process, plugin initialised again, same pixels.
    const int32_t restart_status = distimgui_broker_restart(broker);
    CHECK(restart_status == 0, "broker restart");
    CHECK(distimgui_broker_alive(broker) == 1, "broker is alive after restart");
    std::printf("restarted: process %u\n", static_cast<unsigned>(distimgui_broker_process_id(broker)));

    uint32_t after_restart = 0;
    status = 0;
    for (int frame = 0; frame < 8; frame++)
    {
        after_restart = Frame(broker, 1, &status);
    }
    CHECK(status == 0, "gauge call after the restart");
    std::printf("after restart: reference %08x broker %08x\n", reference_hash, after_restart);
    CHECK(before_crash == reference_hash, "the broker drew the reference gauge before the crash");
    CHECK(after_restart == reference_hash, "the restarted broker draws the reference gauge again");

    // In/out scalar argument: the plugin increments the value and the host sees the new value.
    int32_t counter = 41;
    distimgui_arg bump = {};
    bump.kind = DISTIMGUI_ARG_INT;
    bump.value = &counter;
    int32_t bump_result = 0;
    const int32_t bump_status = distimgui_broker_call(broker, "acme", "Bump", &bump, 1, &bump_result);
    CHECK(bump_status == 0, "Bump call");
    CHECK(counter == 42 && bump_result == 42, "in/out scalar argument is written back");
    std::printf("write-back: 41 -> %d (result %d)\n", counter, bump_result);

    distimgui_broker_stop(broker);
    distimgui_host_services_reset();
    distimgui_null_shutdown();
    ImGui::DestroyContext();

    if (g_failures != 0)
    {
        std::fprintf(stderr, "broker crash: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("broker crash: ok\n");
    return 0;
}
