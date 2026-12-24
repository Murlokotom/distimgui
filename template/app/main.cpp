// The template application: a display module plus the example widgets.
//
// It includes no OpenGL, Direct3D, Vulkan, GLFW or Win32 header — the display module owns all of that
// (ADR 0010). The file is intentionally short: everything else lives in the module.

#include "imgui.h"

#include "dist/distimgui_demo.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_fonts.h"
#include "example/gauge.h"
#include "tunnel/distimgui_tunnel.h"

#include <cstdio>

namespace
{
float g_load = 0.62f;
float g_quality = 0.35f;
float g_color[4] = {0.24f, 0.62f, 0.92f, 1.0f};

void Gauge(const char* label, float* value, const float* color)
{
    // Direct call: the module's C entry point.
    example_gauge(label, value, nullptr, color);
}

void GaugeThroughTunnel(const char* label, float* value, const float* color)
{
    // The same widget by name: no signature, no header beyond the tunnel (ADR 0012).
    distimgui_call* call = distimgui_call_begin("example", "Gauge");
    distimgui_call_push_str(call, label);
    distimgui_call_push_float(call, value);
    // Slots are positional: to reach the colour, the size slot has to be filled. A prefix is enough
    // only when the caller stops at an optional parameter, e.g. label + value.
    float size[2] = {140.0f, 80.0f};
    distimgui_call_push_vec2(call, size);
    distimgui_call_push_vec4(call, const_cast<float*>(color));
    int clicked = 0;
    if (distimgui_call_exec(call, &clicked) != DISTIMGUI_CALL_OK)
    {
        std::fprintf(stderr, "tunnel: %s\n", distimgui_call_error(call));
    }
    distimgui_call_end(call);
}

void Ui(void* /*user*/)
{
    ImGui::SetNextWindowSize(ImVec2(520.0f, 360.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("distimgui template");
    ImGui::TextUnformatted("a module with its own visual element");
    Gauge("load", &g_load, g_color);
    ImGui::SliderFloat("load value", &g_load, 0.0f, 1.0f);
    GaugeThroughTunnel("quality", &g_quality, g_color);
    ImGui::SliderFloat("quality value", &g_quality, 0.0f, 1.0f);
    ImGui::ColorEdit4("gauge colour", g_color);
    if (ImGui::Button("Demo window"))
    {
        distimgui_demo_show_window();
    }
    ImGui::Text("fps: %.1f", static_cast<double>(ImGui::GetIO().Framerate));
    ImGui::End();
}
}  // namespace

int main()
{
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "font module failed\n");
        return 1;
    }
    ImGui::GetIO().Fonts->AddFontDefault();

    example_register_tunnel();

    distimgui_display_desc description = {};
    description.width = 960;
    description.height = 640;
    description.title = "distimgui template";
    description.visible = 1;

    distimgui_display* display = nullptr;
    if (distimgui_display_create(&description, &display) != 0)
    {
        std::fprintf(stderr, "display module failed\n");
        return 2;
    }

    const int status = distimgui_display_run(display, Ui, nullptr);

    distimgui_display_destroy(display);
    ImGui::DestroyContext();
    return status;
}
