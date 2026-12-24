#include "example/gauge.h"

#include "imgui.h"

#include "tunnel/distimgui_tunnel.h"

#include <cmath>

/**
 * The gauge, its tunnel table and its identity (ADR 0012, ADR 0013).
 *
 * An external module cannot use the in-tree distimgui_add_module() helper, so the identity is filled
 * by hand. The ABI hash comes from dist_imgui_abi, which every image links.
 */

namespace
{
const ImVec4 kDefaultColor(0.24f, 0.62f, 0.92f, 1.0f);

ImVec4 ClampedColor(const float* rgba)
{
    const ImVec4 color = rgba != nullptr ? ImVec4(rgba[0], rgba[1], rgba[2], rgba[3]) : kDefaultColor;
    return ImVec4(color.x < 0.0f ? 0.0f : (color.x > 1.0f ? 1.0f : color.x),
                  color.y < 0.0f ? 0.0f : (color.y > 1.0f ? 1.0f : color.y),
                  color.z < 0.0f ? 0.0f : (color.z > 1.0f ? 1.0f : color.z),
                  color.w < 0.0f ? 0.0f : (color.w > 1.0f ? 1.0f : color.w));
}

int AdaptGauge(distimgui_arg* args, uint32_t count, int* result)
{
    if (count < 1u)
    {
        return DISTIMGUI_CALL_TOO_FEW_ARGS;
    }
    if (count > 4u)
    {
        return DISTIMGUI_CALL_TOO_MANY_ARGS;
    }
    // Validate the whole list first: the registry may try this adapter among others.
    if (args[0].kind != DISTIMGUI_ARG_STR || args[0].value == nullptr)
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 1u && (args[1].kind != DISTIMGUI_ARG_FLOAT || args[1].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 2u && (args[2].kind != DISTIMGUI_ARG_VEC2 || args[2].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }
    if (count > 3u && (args[3].kind != DISTIMGUI_ARG_VEC4 || args[3].value == nullptr))
    {
        return DISTIMGUI_CALL_KIND_MISMATCH;
    }

    const char* label = static_cast<const char*>(args[0].value);
    const float* value = count > 1u ? static_cast<const float*>(args[1].value) : nullptr;
    const float* size = count > 2u ? static_cast<const float*>(args[2].value) : nullptr;
    const float* color = count > 3u ? static_cast<const float*>(args[3].value) : nullptr;

    const int clicked = example_gauge(label, value, size, color);
    if (result != nullptr)
    {
        *result = clicked;
    }
    return DISTIMGUI_CALL_OK;
}

const uint32_t kKinds[] = {DISTIMGUI_ARG_STR, DISTIMGUI_ARG_FLOAT, DISTIMGUI_ARG_VEC2, DISTIMGUI_ARG_VEC4};
const distimgui_tunnel_entry kEntries[] = {
    {"Gauge", 1u, 4u, 1u, kKinds, &AdaptGauge},
};

const distimgui_compat kCompat[] = {
    {"imgui", 19210u, 19399u, 2u, 2u, /*requires*/ 1u, /*forbids*/ 0u},
};
const distimgui_capability kCapabilities[] = {
    {"widget.kind", "gauge"},
    {"tunnel.module", "example"},
};
}  // namespace

extern "C" int example_gauge(const char* label, const float* value, const float* size_xy, const float* color_rgba)
{
    if (label == nullptr)
    {
        label = "";
    }
    float fraction = value != nullptr ? *value : 0.0f;
    fraction = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);

    const ImVec2 size(size_xy != nullptr ? size_xy[0] : 160.0f, size_xy != nullptr ? size_xy[1] : 90.0f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 center(origin.x + size.x * 0.5f, origin.y + size.y * 0.85f);
    const float radius = (size.x < size.y * 1.6f ? size.x : size.y * 1.6f) * 0.45f;

    const bool clicked = ImGui::InvisibleButton(label, size);
    ImDrawList* draw = ImGui::GetWindowDrawList();

    const ImU32 track = ImGui::GetColorU32(ImVec4(0.18f, 0.18f, 0.20f, 1.0f));
    const ImU32 needle = ImGui::GetColorU32(ClampedColor(color_rgba));
    const ImU32 text_color = ImGui::GetColorU32(ImVec4(0.85f, 0.85f, 0.88f, 1.0f));

    // A semicircle from pi (left) to 2*pi (right); the value sweeps it clockwise.
    const float start = 3.14159265f;
    const float angle = start + 3.14159265f * fraction;

    draw->PathClear();
    draw->PathArcTo(center, radius, start, 2.0f * 3.14159265f, 32);
    draw->PathStroke(track, 0, 6.0f);

    draw->PathClear();
    draw->PathArcTo(center, radius, start, angle, 32);
    draw->PathStroke(needle, 0, 6.0f);

    const ImVec2 tip(center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius);
    draw->AddLine(center, tip, needle, 2.0f);
    draw->AddCircleFilled(center, 4.0f, needle, 12);

    const ImVec2 text_size = ImGui::CalcTextSize(label);
    draw->AddText(ImVec2(center.x - text_size.x * 0.5f, center.y + 6.0f), text_color, label);
    return clicked ? 1 : 0;
}

extern "C" void example_register_tunnel(void)
{
    distimgui_tunnel_register_module("example", kEntries, static_cast<uint32_t>(sizeof(kEntries) / sizeof(kEntries[0])));
    distimgui_tunnel_install();
}

extern "C" const distimgui_module_info* example_module_info(void)
{
    static distimgui_module_info info = {};
    static bool ready = false;
    if (!ready)
    {
        info.struct_size = sizeof(info);
        info.module_id = "example.widgets";
        info.display_name = "example gauges";
        info.module_version = "0.1.0";
        info.builder = "distimgui-template";
        info.abi_hash = distimgui_abi_hash();
        info.abi_version = DISTIMGUI_ABI_VERSION;
        info.built_imgui_version = IMGUI_VERSION_NUM;
        info.build_flags = 0;
        info.cxx_standard = static_cast<uint32_t>((__cplusplus / 100) % 100);
        info.compiler = "template";
        info.compat = kCompat;
        info.compat_count = 1u;
        info.capabilities = kCapabilities;
        info.capability_count = 2u;
        ready = true;
    }
    return &info;
}
