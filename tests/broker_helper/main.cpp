// Host-side test of the optional C++ broker helper (include/sdk/distimgui_broker_client.hpp):
// the same gauge plugin is called through the broker with Session/Call instead of raw
// distimgui_broker_call() + distimgui_arg[] arrays.

#include "imgui.h"

#include "dist/distimgui_renderer_null.h"
#include "host/distimgui_broker.h"
#include "host/distimgui_host_services.h"
#include "renderer/distimgui_renderer_caps.h"
#include "sdk/distimgui_broker_client.hpp"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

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

void RunFrame(const distimgui::broker::Session& session)
{
    distimgui_null_new_frame();
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(300.0f, 220.0f), ImGuiCond_Always);
    ImGui::Begin("broker helper");
    float value = 0.62f;
    float size[2] = {180.0f, 100.0f};
    float color[4] = {0.9f, 0.45f, 0.2f, 1.0f};
    auto call = session.call("acme", "Gauge", "gauge", value, size, color);
    CHECK(call.valid(), "call is valid");
    const std::int32_t status = call.exec();
    CHECK(status == 0, "Gauge over the broker helper");
    CHECK(call.ok(), "Gauge call ok()");
    CHECK(call.result() == 0, "Gauge click result");
    CHECK(call.status_text() != nullptr && std::strcmp(call.status_text(), "ok") == 0, "status text for ok");
    ImGui::End();
    ImGui::Render();
    distimgui_null_render_draw_data(ImGui::GetDrawData());
    distimgui_host_services_poll();
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: broker_helper_test <broker-exe> <gauge-plugin>\n");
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
    CHECK(distimgui_renderer_caps(&caps) == 0, "null renderer reports its caps");
    distimgui_host_services_set_render_caps(&caps);

    const char* reason = nullptr;
    distimgui::broker::Session session = distimgui::broker::Session::start_widget(argv[1], argv[2], &caps, &reason);
    CHECK(session.valid(), reason != nullptr && reason[0] != '\0' ? reason : "broker start");
    if (!session)
    {
        std::fprintf(stderr, "broker start failed: %s\n", reason != nullptr ? reason : "(no reason)");
        return 1;
    }
    CHECK(session.alive(), "session alive");
    CHECK(session.process_id() != 0 && session.process_id() != GetCurrentProcessId(), "plugin runs in another process");
    std::printf("broker: process %u (host %u)\n", static_cast<unsigned>(session.process_id()), static_cast<unsigned>(GetCurrentProcessId()));

    for (int frame = 0; frame < 2; frame++)
    {
        RunFrame(session);
    }

    // Explicit builder form (C++17) and C++20 std::span overloads inside a host frame: Gauge
    // queries host widgets (invisible button, text metrics, colours), so it runs inside Begin/End.
    distimgui_null_new_frame();
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(300.0f, 220.0f), ImGuiCond_Always);
    ImGui::Begin("broker helper builder");
    float value = 0.4f;
    float size[2] = {120.0f, 80.0f};
    float color[4] = {0.2f, 0.8f, 0.4f, 1.0f};
    distimgui::broker::Call gauge(session.raw(), "acme", "Gauge");
    gauge.arg("gauge").arg(value).vec2(size).vec4(color);
    CHECK(gauge.arg_count() == 4, "builder argument count");
    CHECK(gauge.exec() == 0 && gauge.ok(), "Gauge through the explicit builder");
    CHECK(gauge.result() == 0, "explicit builder click result");

    // C++20 span overloads (the test target is compiled as C++20):
#if __cplusplus >= 202002L
    auto span_call = session.call("acme", "Gauge");
    span_call.arg("gauge").arg(value).vec2(std::span<const float, 2>(size)).vec4(std::span<const float, 4>(color));
    CHECK(span_call.exec() == 0 && span_call.ok(), "Gauge through std::span arguments");
#endif
    ImGui::End();
    ImGui::Render();
    distimgui_null_render_draw_data(ImGui::GetDrawData());
    distimgui_host_services_poll();

    // In/out integer write-back (the plugin's Bump increments the argument and returns the new value).
    std::int32_t counter = 41;
    auto bump = session.call("acme", "Bump", counter);
    CHECK(bump.exec() == 0, "Bump over the broker helper");
    CHECK(counter == 42, "Bump wrote the incremented value back to the caller variable");
    CHECK(bump.result() == 42, "Bump result");
    auto bump_twice = session.call("acme", "Bump", counter);
    CHECK(bump_twice.exec() == 0 && counter == 43 && bump_twice.result() == 43, "Bump twice");

    // Errors are reported as statuses, not crashes.
    auto unknown = session.call("acme", "NoSuchWidget");
    const std::int32_t unknown_status = unknown.exec();
    CHECK(unknown_status != 0, "unknown function fails");
    CHECK(!unknown.ok(), "unknown function ok() is false");
    CHECK(unknown.status_text() != nullptr && std::strlen(unknown.status_text()) > 0, "status text for an error");

    distimgui::broker::Call no_broker(nullptr, "acme", "Gauge");
    CHECK(!no_broker.valid(), "null broker is invalid");
    CHECK(no_broker.exec() == -1, "invalid call returns -1");
    CHECK(std::strlen(distimgui::broker::describe_status(DISTIMGUI_BROKER_STATUS_DEAD)) > 0, "describe_status(dead)");
    CHECK(std::strlen(distimgui::broker::describe_status(DISTIMGUI_CALL_UNKNOWN_FUNCTION)) > 0, "describe_status(unknown)");

    distimgui::broker::Call too_long(session.raw(), "acme", "Gauge");
    too_long.arg(std::string(200, 'x'));
    CHECK(!too_long.valid(), "strings longer than the broker limit are rejected");

    distimgui::broker::Call too_many(session.raw(), "acme", "Gauge");
    for (int i = 0; i < static_cast<int>(distimgui::broker::Call::max_args) + 1; i++)
    {
        too_many.arg(i);
    }
    CHECK(!too_many.valid(), "more arguments than the broker limit are rejected");

    // Restart keeps the session usable with a fresh plugin process.
    CHECK(session.restart(), "session restart");
    CHECK(session.alive(), "session alive after restart");
    std::int32_t after_restart = 10;
    auto bump_after = session.call("acme", "Bump", after_restart);
    CHECK(bump_after.exec() == 0 && after_restart == 11 && bump_after.result() == 11, "Bump after restart");

    session.reset();
    CHECK(!session.valid(), "session reset stops the broker");

    distimgui_host_services_reset();
    distimgui_null_shutdown();
    ImGui::DestroyContext();

    if (g_failures != 0)
    {
        std::fprintf(stderr, "broker helper: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("broker helper: ok\n");
    return 0;
}
