// The template plugin implementation. The same widget is drawn either with direct Dear ImGui calls
// (STATIC/SHARED) or through the host services UI tunnel (IPLUGIN).

#include "distimgui_template/gadget.hpp"

#include <cstdio>
#include <string>

#if !defined(DISTIMGUI_TEMPLATE_DIRECT)
#include "host/distimgui_host.h"
#include "host/distimgui_plugin.h"
#include "host/distimgui_ui_tunnel.h"
#include "sdk/distimgui_sdk.hpp"
#endif

namespace
{
#if !defined(DISTIMGUI_TEMPLATE_DIRECT)
const distimgui_host_services* g_host = nullptr;
#endif

int DrawGadget(int* clicks, float* value)
{
    if (clicks == nullptr || value == nullptr)
    {
        return 0;
    }
    int changed = 0;
#if defined(DISTIMGUI_TEMPLATE_DIRECT)
    ImGui::PushID("template_gadget");
    ImGui::TextUnformatted("DistImGui template gadget");
    if (ImGui::Button("Click me"))
    {
        (*clicks)++;
        changed = 1;
    }
    ImGui::SameLine();
    ImGui::Text("clicks: %d", *clicks);
    if (ImGui::SliderFloat("amount", value, 0.0f, 1.0f, "%.2f"))
    {
        changed = 1;
    }
    ImGui::ProgressBar(*value, ImVec2(-FLT_MIN, 0.0f), nullptr);
    ImGui::PopID();
#else
    if (g_host == nullptr || g_host->version < 5u || g_host->ui == nullptr)
    {
        return 0;
    }
    const distimgui_ui_tunnel* ui = g_host->ui;
    void* user = g_host->user;
    ui->push_id_str(user, "template_gadget");
    ui->text_unformatted(user, "DistImGui template gadget", nullptr);
    if (ui->button(user, "Click me", 0.0f, 0.0f) != 0)
    {
        (*clicks)++;
        changed = 1;
    }
    ui->same_line(user, 0.0f, -1.0f);
    char label[64];
    std::snprintf(label, sizeof(label), "clicks: %d", *clicks);
    ui->text_unformatted(user, label, nullptr);
    const distimgui_float_result slider = ui->slider_float(user, "amount", *value, 0.0f, 1.0f, "%.2f", 0);
    if (slider.changed != 0)
    {
        *value = slider.value;
        changed = 1;
    }
    ui->progress_bar(user, *value, -1.0f, 0.0f, nullptr);
    ui->pop_id(user);
#endif
    return changed;
}

#if defined(DISTIMGUI_TEMPLATE_DIRECT)

}  // namespace

namespace DistImGuiTemplate
{
int Gadget(int* clicks, float* value)
{
    return DrawGadget(clicks, value);
}
}  // namespace DistImGuiTemplate

#else

int32_t AdaptGadget(distimgui_arg* args, uint32_t count, int32_t* result)
{
    if (count != 2u)
    {
        return count < 2u ? DISTIMGUI_CALL_TOO_FEW_ARGS : DISTIMGUI_CALL_TOO_MANY_ARGS;
    }
    if (args[0].kind != DISTIMGUI_ARG_INT || args[1].kind != DISTIMGUI_ARG_FLOAT || args[0].value == nullptr || args[1].value == nullptr)
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    const int changed = DrawGadget(static_cast<int*>(args[0].value), static_cast<float*>(args[1].value));
    if (result != nullptr)
    {
        *result = changed;
    }
    return DISTIMGUI_CALL_OK;
}

const uint32_t kGadgetKinds[] = {DISTIMGUI_ARG_INT, DISTIMGUI_ARG_FLOAT};
const distimgui_tunnel_entry kEntries[] = {
    {"Gadget", 2u, 2u, 1u, kGadgetKinds, &AdaptGadget},
};

const char* CompilerName()
{
#if defined(__clang__)
    return "clang " __clang_version__;
#elif defined(__GNUC__)
    return "gcc " __VERSION__;
#else
    return "unknown";
#endif
}

int32_t PluginInit(const distimgui_host_services* host, void** out_state, const char** out_reason)
{
    if (out_state != nullptr)
    {
        *out_state = nullptr;
    }
    if (host == nullptr || out_state == nullptr)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host services are missing";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    if (host->version < 5u || host->struct_size < sizeof(distimgui_host_services) || host->ui == nullptr ||
        host->ui->version < DISTIMGUI_UI_TUNNEL_VERSION)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host services v5 with the UI tunnel are required";
        }
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }
    g_host = host;
    if (host->tunnel_register(host->user, "template", kEntries, static_cast<uint32_t>(sizeof(kEntries) / sizeof(kEntries[0]))) != 0)
    {
        g_host = nullptr;
        if (out_reason != nullptr)
        {
            *out_reason = "tunnel registration failed";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    *out_state = const_cast<distimgui_host_services*>(host);
    return DISTIMGUI_PLUGIN_OK;
}

void PluginShutdown(void* /*state*/)
{
    g_host = nullptr;
}

const char* PluginManifest()
{
    static const std::string manifest = []()
    {
        distimgui::sdk::Manifest m("template", "DistImGui template gadget", "0.1.0", CompilerName());
        m.services(5, DISTIMGUI_HOST_SERVICES_VERSION)
            .capability("widgets", "true")
            .capability("ui_tunnel", "5")
            .requirement("host_services", "5")
            .widget("template", "Gadget", "int,float", 2, 2, "int", "Draws the template gadget in the current window; clicks and amount are in/out");
        return m.json();
    }();
    return manifest.c_str();
}

const distimgui_plugin_export kExport = {
    sizeof(distimgui_plugin_export),
    DISTIMGUI_PLUGIN_ISOLATION_C_ABI,
    5u,
    DISTIMGUI_HOST_SERVICES_VERSION,
    "template",
    "DistImGui template gadget",
    "0.1.0",
    CompilerName(),
    &PluginInit,
    &PluginShutdown,
    nullptr,
    &PluginManifest,
};

}  // namespace

extern "C" DISTIMGUI_PLUGIN_API const distimgui_plugin_export* distimgui_plugin_export_v1(void)
{
    return &kExport;
}

#endif
