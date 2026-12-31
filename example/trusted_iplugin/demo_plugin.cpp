// Trusted Dear ImGui demo plugin (ADR 0023): DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI.
//
// The plugin compiles the host's exact imgui.h / imgui_internal.h copies and the generated
// function-table forwarders/ABI probe. It imports no host symbol, binds its private GImGui to the
// host context and draws the standard Dear ImGui demo window through ImGui::ShowDemoWindow().

#include "imgui.h"
#include "imgui_internal.h"

#include "host/distimgui_host.h"
#include "host/distimgui_imgui_abi.h"
#include "host/distimgui_plugin.h"
#include "host/distimgui_trusted_imgui.hpp"

#include <cstdio>
#include <cstdlib>

#if defined(_WIN32)
#define DEMO_PLUGIN_API __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define DEMO_PLUGIN_API __attribute__((visibility("default")))
#else
#define DEMO_PLUGIN_API
#endif

namespace
{
struct State
{
    const distimgui_host_services* host = nullptr;
    bool show_demo = true;
    int after_load = 0;
    int before_unload = 0;
    int begin_count = 0;
    int frame_count = 0;
    int end_count = 0;
    int recover_count = 0;
};

int32_t PluginInit(const distimgui_host_services* host, void** out_state, const char** out_reason)
{
    if (host == nullptr || host->struct_size < sizeof(distimgui_host_services) || host->version < 7u)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "trusted ImGui demo plugin needs host services version 7";
        }
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }
    const char* reason = nullptr;
    if (distimgui_trusted_imgui_bind(host, &reason) != 0)
    {
        if (out_reason != nullptr)
        {
            *out_reason = reason != nullptr ? reason : "cannot bind the host ImGui context";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    State* state = new State();
    state->host = host;
    *out_state = state;
    return DISTIMGUI_PLUGIN_OK;
}

void PluginShutdown(void* state_ptr)
{
    delete static_cast<State*>(state_ptr);
}

void PluginAfterLoad(void* state_ptr)
{
    static_cast<State*>(state_ptr)->after_load++;
}

void PluginBeforeUnload(void* state_ptr)
{
    static_cast<State*>(state_ptr)->before_unload++;
}

void PluginBeginFrame(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    state->begin_count++;
}

void PluginFrame(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    state->frame_count++;

    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(400.0f, 200.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Trusted demo plugin"))
    {
        ImGui::TextUnformatted("Isolation: DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI");
        ImGui::Text("Module: %s", "demo.trusted");
        ImGui::Checkbox("Show Dear ImGui demo", &state->show_demo);
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window != nullptr)
        {
            ImGui::Text("window id: %u", static_cast<unsigned int>(window->ID));
        }
        ImGui::Text("GImGui bound: %s", ImGui::GetCurrentContext() == GImGui ? "yes" : "no");
        ImGui::Text("hooks: after_load=%d begin=%d frame=%d end=%d recover=%d",
                    state->after_load,
                    state->begin_count,
                    state->frame_count,
                    state->end_count,
                    state->recover_count);
    }
    ImGui::End();

    if (state->show_demo)
    {
        ImGui::ShowDemoWindow(&state->show_demo);
    }
}

void PluginEndFrame(void* state_ptr)
{
    static_cast<State*>(state_ptr)->end_count++;
}

int32_t PluginRecover(void* state_ptr, const distimgui_host_services* host, void* new_context, const char** out_reason)
{
    State* state = static_cast<State*>(state_ptr);
    if (host == nullptr || new_context == nullptr || host->imgui_context != new_context)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "recovery received a foreign ImGui context";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    const char* reason = nullptr;
    if (distimgui_trusted_imgui_bind(host, &reason) != 0)
    {
        if (out_reason != nullptr)
        {
            *out_reason = reason != nullptr ? reason : "rebind failed";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    state->host = host;
    state->recover_count++;
    return DISTIMGUI_PLUGIN_OK;
}

const char* PluginManifest(void)
{
    return "{\"schema\":\"distimgui.plugin/1\",\"module_id\":\"demo.trusted\","
           "\"display_name\":\"Trusted ImGui demo\",\"version\":\"1.0.0\","
           "\"isolation\":\"trusted-imgui\",\"widgets\":[]}";
}

const distimgui_plugin_export kExport = {
    sizeof(distimgui_plugin_export),
    DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI,
    7u,
    7u,
    "demo.trusted",
    "Trusted ImGui demo",
    "1.0.0",
#if defined(__clang__)
    "clang " __clang_version__,
#elif defined(__GNUC__)
    "gcc " __VERSION__,
#else
    "unknown",
#endif
    &PluginInit,
    &PluginShutdown,
    &PluginFrame,
    &PluginManifest,
    DISTIMGUI_PLUGIN_FLAG_TRUSTED,
    0u,
    &distimgui_imgui_abi_descriptor,
    &PluginAfterLoad,
    &PluginBeforeUnload,
    &PluginBeginFrame,
    &PluginEndFrame,
    &PluginRecover,
};
}  // namespace

extern "C" DEMO_PLUGIN_API const distimgui_plugin_export* distimgui_plugin_export_v1(void)
{
    return &kExport;
}
