// Trusted Dear ImGui plugin fixture (ADR 0023).
//
// Compiled against the host's exact imgui.h / imgui_internal.h copies and the generated function
// table forwarders. It links no Dear ImGui and no distimgui library; every ImGui:: call goes through
// the host table, and its private GImGui is bound to the one host context.

#include "imgui.h"
#include "imgui_internal.h"

#include "host/distimgui_host.h"
#include "host/distimgui_imgui_abi.h"
#include "host/distimgui_plugin.h"
#include "host/distimgui_trusted_imgui.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

#if defined(_WIN32)
#define TRUSTED_TEST_API __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define TRUSTED_TEST_API __attribute__((visibility("default")))
#else
#define TRUSTED_TEST_API
#endif

namespace
{
struct State
{
    const distimgui_host_services* host = nullptr;
    int counter = 0;
    int after_load = 0;
    int before_unload = 0;
    int begin_count = 0;
    int frame_count = 0;
    int end_count = 0;
    int recover_count = 0;
    int throw_at = 0;
    int context_mismatch = 0;
};

State* g_state = nullptr;

int32_t PluginInit(const distimgui_host_services* host, void** out_state, const char** out_reason)
{
    if (host == nullptr || host->struct_size < sizeof(distimgui_host_services) || host->version < 7u)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "trusted plugin needs host services version 7";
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
    const char* throw_env = std::getenv("DISTIMGUI_TRUSTED_THROW_FRAME");
    state->throw_at = throw_env != nullptr ? std::atoi(throw_env) : 0;
    g_state = state;
    *out_state = state;
    return DISTIMGUI_PLUGIN_OK;
}

void PluginShutdown(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    if (state == g_state)
    {
        g_state = nullptr;
    }
    delete state;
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
    if (ImGui::GetCurrentContext() != GImGui)
    {
        state->context_mismatch++;
    }
    if (state->throw_at > 0 && state->begin_count == state->throw_at)
    {
        state->throw_at = 0;
        throw std::runtime_error("trusted probe requested exception");
    }
}

void PublishStats(State* state)
{
    char stats[256];
    std::snprintf(stats,
                  sizeof(stats),
                  "after_load=%d before_unload=%d begin=%d frame=%d end=%d recover=%d mismatch=%d",
                  state->after_load,
                  state->before_unload,
                  state->begin_count,
                  state->frame_count,
                  state->end_count,
                  state->recover_count,
                  state->context_mismatch);
    ImGui::SetClipboardText(stats);
}

void PluginFrame(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    state->frame_count++;
    ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Trusted probe"))
    {
        ImGui::Text("trusted frame %d", state->counter++);
        ImGui::Text("context %d", ImGui::GetCurrentContext() == GImGui ? 1 : 0);
        ImGuiTextBuffer buffer;
        buffer.appendf("buffer %d", state->frame_count);
        ImGui::TextUnformatted(buffer.c_str());
        if (ImGui::Button("trusted button"))
        {
            state->counter += 10;
        }
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window != nullptr)
        {
            ImGui::Text("window %u", static_cast<unsigned int>(window->ID));
        }
    }
    ImGui::End();
    PublishStats(state);
}

void PluginEndFrame(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    state->end_count++;
    PublishStats(state);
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
    return "{\"schema\":\"distimgui.plugin/1\",\"module_id\":\"acme.trusted\",\"display_name\":\"Trusted probe\","
           "\"version\":\"0.1.0\",\"isolation\":\"trusted-imgui\",\"widgets\":[]}";
}

const distimgui_imgui_abi* PluginAbi(void)
{
    const distimgui_imgui_abi* real = distimgui_imgui_abi_descriptor();
    const char* bad = std::getenv("DISTIMGUI_TRUSTED_BAD_ABI");
    if (bad == nullptr || bad[0] == '\0')
    {
        return real;
    }
    static distimgui_imgui_abi copy;
    copy = *real;
    if (std::strcmp(bad, "version") == 0)
    {
        copy.imgui_version += 1u;
    }
    else if (std::strcmp(bad, "imconfig") == 0)
    {
        copy.imconfig_hash ^= 1ull;
    }
    else if (std::strcmp(bad, "layout") == 0)
    {
        copy.layout_hash ^= 1ull;
    }
    else
    {
        copy.compiler_family = DISTIMGUI_IMGUI_COMPILER_UNKNOWN;
    }
    return &copy;
}

const distimgui_plugin_export kExport = {
    sizeof(distimgui_plugin_export),
    DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI,
    7u,
    7u,
    "acme.trusted",
    "Trusted probe",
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
    &PluginFrame,
    &PluginManifest,
    DISTIMGUI_PLUGIN_FLAG_TRUSTED,
    0u,
    &PluginAbi,
    &PluginAfterLoad,
    &PluginBeforeUnload,
    &PluginBeginFrame,
    &PluginEndFrame,
    &PluginRecover,
};
}  // namespace

extern "C" TRUSTED_TEST_API const distimgui_plugin_export* distimgui_plugin_export_v1(void)
{
    return &kExport;
}
