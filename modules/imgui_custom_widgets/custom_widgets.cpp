#include "imgui.h"

#include "custom/distimgui_custom_widgets.h"
#include "tunnel/distimgui_tunnel.h"

/**
 * A widget Dear ImGui does not have, published both directly and through the tunnel (ADR 0012).
 *
 * The two entry points share one implementation, so the tunnel cannot change what is drawn: the
 * adapter only turns typed slots into arguments.
 */

namespace
{
const ImVec4 kDefaultTop(0.24f, 0.58f, 0.96f, 1.0f);
const ImVec4 kDefaultBottom(0.09f, 0.22f, 0.55f, 1.0f);
const ImVec4 kDefaultText(1.0f, 1.0f, 1.0f, 1.0f);

ImVec4 SlotColor(const float* rgba, const ImVec4& fallback)
{
    if (rgba == nullptr)
    {
        return fallback;
    }
    return ImVec4(rgba[0], rgba[1], rgba[2], rgba[3]);
}

ImVec4 Dimmed(const ImVec4& color, bool enabled)
{
    if (enabled)
    {
        return color;
    }
    const float grey = color.x * 0.30f + color.y * 0.59f + color.z * 0.11f;
    const float mix = 0.75f;
    return ImVec4(color.x * (1.0f - mix) + grey * mix * 0.6f,
                  color.y * (1.0f - mix) + grey * mix * 0.6f,
                  color.z * (1.0f - mix) + grey * mix * 0.6f,
                  color.w * 0.6f);
}
}  // namespace

extern "C" int distimgui_gradient_button(const char* label, const float* top_rgba, const float* bottom_rgba, const float* size_xy, int enabled)
{
    if (label == nullptr)
    {
        label = "";
    }
    const bool interactive = enabled != 0;

    const ImVec2 text_size = ImGui::CalcTextSize(label);
    ImVec2 size(size_xy != nullptr ? size_xy[0] : 0.0f, size_xy != nullptr ? size_xy[1] : 0.0f);
    if (size.x <= 0.0f)
    {
        size.x = text_size.x + 24.0f;
    }
    if (size.y <= 0.0f)
    {
        size.y = ImGui::GetFrameHeight();
    }

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 end(origin.x + size.x, origin.y + size.y);

    bool pressed = false;
    if (interactive)
    {
        pressed = ImGui::InvisibleButton(label, size);
    }
    else
    {
        // Still occupy the space and keep the layout identical to the interactive case.
        ImGui::Dummy(size);
    }

    const float rounding = 4.0f;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImU32 top = ImGui::GetColorU32(Dimmed(SlotColor(top_rgba, kDefaultTop), interactive));
    const ImU32 bottom = ImGui::GetColorU32(Dimmed(SlotColor(bottom_rgba, kDefaultBottom), interactive));
    const ImU32 border = ImGui::GetColorU32(ImVec4(0.0f, 0.0f, 0.0f, 0.55f));
    const ImU32 text = ImGui::GetColorU32(Dimmed(kDefaultText, interactive));

    draw->AddRectFilledMultiColor(origin, end, top, top, bottom, bottom);
    draw->AddRect(origin, end, border, rounding);
    draw->AddText(ImVec2(origin.x + (size.x - text_size.x) * 0.5f, origin.y + (size.y - text_size.y) * 0.5f), text, label);
    return pressed ? 1 : 0;
}

namespace
{
int AdaptGradientButton(distimgui_arg* args, uint32_t count, int* result)
{
    if (count < 1u)
    {
        return DISTIMGUI_CALL_TOO_FEW_ARGS;
    }
    if (count > 5u)
    {
        return DISTIMGUI_CALL_TOO_MANY_ARGS;
    }

    // Validate the whole list first: the registry may try this adapter as one of several overloads.
    if (args[0].kind != DISTIMGUI_ARG_STR || args[0].value == nullptr)
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 1u && (args[1].kind != DISTIMGUI_ARG_VEC4 || args[1].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 2u && (args[2].kind != DISTIMGUI_ARG_VEC4 || args[2].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 3u && (args[3].kind != DISTIMGUI_ARG_VEC2 || args[3].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 4u && (args[4].kind != DISTIMGUI_ARG_INT || args[4].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }

    const char* label = static_cast<const char*>(args[0].value);
    const float* top = count > 1u ? static_cast<const float*>(args[1].value) : nullptr;
    const float* bottom = count > 2u ? static_cast<const float*>(args[2].value) : nullptr;
    const float* size = count > 3u ? static_cast<const float*>(args[3].value) : nullptr;
    const int enabled = count > 4u ? *static_cast<int*>(args[4].value) : 1;

    const int pressed = distimgui_gradient_button(label, top, bottom, size, enabled);
    if (result != nullptr)
    {
        *result = pressed;
    }
    return DISTIMGUI_CALL_OK;
}

const uint32_t kGradientKinds[] = {DISTIMGUI_ARG_STR, DISTIMGUI_ARG_VEC4, DISTIMGUI_ARG_VEC4, DISTIMGUI_ARG_VEC2, DISTIMGUI_ARG_INT};

const distimgui_tunnel_entry kEntries[] = {
    {"GradientButton", 1u, 5u, 1u, kGradientKinds, &AdaptGradientButton},
};
}  // namespace

extern "C" void distimgui_tunnel_register_custom_widgets(void)
{
    distimgui_tunnel_register_module("custom", kEntries, static_cast<uint32_t>(sizeof(kEntries) / sizeof(kEntries[0])));
    distimgui_tunnel_install();
}
