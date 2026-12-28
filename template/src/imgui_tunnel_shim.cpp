// Minimal ImGui API shim for the template IPLUGIN: ordinary ImGui:: calls are forwarded to the
// host's UI tunnel instead of linking Dear ImGui. Extend the list below as your widget grows.

#include "imgui_tunnel_shim.h"

#include "imgui.h"

#include "host/distimgui_ui_tunnel.h"

#include <cstdarg>
#include <cstdio>
#include <string>

namespace
{
const distimgui_host_services* g_host = nullptr;

const distimgui_ui_tunnel* Ui()
{
    return g_host != nullptr && g_host->version >= 5u ? g_host->ui : nullptr;
}

void* User()
{
    return g_host != nullptr ? g_host->user : nullptr;
}

std::string FormatText(const char* format, va_list args)
{
    if (format == nullptr)
    {
        return {};
    }
    char stack_buffer[512];
    va_list copy;
    va_copy(copy, args);
    const int required = std::vsnprintf(stack_buffer, sizeof(stack_buffer), format, copy);
    va_end(copy);
    if (required <= 0)
    {
        return {};
    }
    std::string text;
    if (static_cast<std::size_t>(required) < sizeof(stack_buffer))
    {
        text.assign(stack_buffer, static_cast<std::size_t>(required));
        return text;
    }
    text.resize(static_cast<std::size_t>(required));
    std::vsnprintf(text.data(), text.size() + 1u, format, args);
    return text;
}
}  // namespace

void ImGuiTunnel_SetHost(const distimgui_host_services* host)
{
    g_host = host;
}

namespace ImGui
{
void PushID(const char* str_id)
{
    if (const distimgui_ui_tunnel* ui = Ui())
    {
        ui->push_id_str(User(), str_id != nullptr ? str_id : "");
    }
}

void PopID()
{
    if (const distimgui_ui_tunnel* ui = Ui())
    {
        ui->pop_id(User());
    }
}

void TextUnformatted(const char* text, const char* text_end)
{
    if (const distimgui_ui_tunnel* ui = Ui())
    {
        ui->text_unformatted(User(), text != nullptr ? text : "", text_end);
    }
}

void TextV(const char* fmt, va_list args)
{
    const std::string text = FormatText(fmt, args);
    TextUnformatted(text.c_str(), text.c_str() + text.size());
}

void Text(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    TextV(fmt, args);
    va_end(args);
}

bool Button(const char* label, const ImVec2& size)
{
    const distimgui_ui_tunnel* ui = Ui();
    if (ui == nullptr)
    {
        return false;
    }
    return ui->button(User(), label != nullptr ? label : "", size.x, size.y) != 0;
}

void SameLine(float offset_from_start_x, float spacing)
{
    if (const distimgui_ui_tunnel* ui = Ui())
    {
        ui->same_line(User(), offset_from_start_x, spacing);
    }
}

bool SliderFloat(const char* label, float* v, float v_min, float v_max, const char* format, ImGuiSliderFlags flags)
{
    const distimgui_ui_tunnel* ui = Ui();
    if (ui == nullptr || v == nullptr)
    {
        return false;
    }
    const distimgui_float_result result =
        ui->slider_float(User(), label != nullptr ? label : "", *v, v_min, v_max, format != nullptr ? format : "%.3f", flags);
    if (result.changed != 0)
    {
        *v = result.value;
        return true;
    }
    return false;
}

void ProgressBar(float fraction, const ImVec2& size_arg, const char* overlay)
{
    if (const distimgui_ui_tunnel* ui = Ui())
    {
        ui->progress_bar(User(), fraction, size_arg.x, size_arg.y, overlay);
    }
}
}  // namespace ImGui
