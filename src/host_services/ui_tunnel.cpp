// Host implementation of the UI tunnel (host services version 5): runs the Dear ImGui operations a
// third-party widget plugin calls through the tunnel on the host's own context and current window.

#include "imgui.h"
#include "imgui_internal.h"

#include "host/distimgui_host_services.h"
#include "host/distimgui_ui_tunnel.h"

#include <cstring>

namespace
{
ImGuiContext* Context()
{
    return ImGui::GetCurrentContext();
}

ImDrawList* CurrentDrawList()
{
    return Context() != nullptr && ImGui::GetCurrentWindow() != nullptr ? ImGui::GetWindowDrawList() : nullptr;
}

uint32_t AppendUtf8(char* out, uint32_t capacity, uint32_t at, uint32_t codepoint)
{
    char bytes[4];
    uint32_t length = 0;
    if (codepoint < 0x80u)
    {
        bytes[length++] = static_cast<char>(codepoint);
    }
    else if (codepoint < 0x800u)
    {
        bytes[length++] = static_cast<char>(0xC0u | (codepoint >> 6));
        bytes[length++] = static_cast<char>(0x80u | (codepoint & 0x3Fu));
    }
    else if (codepoint < 0x10000u)
    {
        bytes[length++] = static_cast<char>(0xE0u | (codepoint >> 12));
        bytes[length++] = static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[length++] = static_cast<char>(0x80u | (codepoint & 0x3Fu));
    }
    else
    {
        bytes[length++] = static_cast<char>(0xF0u | (codepoint >> 18));
        bytes[length++] = static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu));
        bytes[length++] = static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[length++] = static_cast<char>(0x80u | (codepoint & 0x3Fu));
    }
    for (uint32_t i = 0; i < length && at + 1u < capacity; i++)
    {
        out[at++] = bytes[i];
    }
    return at;
}

/* ------------------------------------------------------------------ frame state */

void UiGetFrameState(void* /*user*/, distimgui_ui_frame_state* out)
{
    if (out == nullptr)
    {
        return;
    }
    std::memset(out, 0, sizeof(*out));
    out->struct_size = sizeof(*out);
    if (Context() == nullptr)
    {
        return;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const ImGuiStyle& style = ImGui::GetStyle();
    const ImGuiContext& g = *GImGui;
    out->config_input_text_cursor_blink = io.ConfigInputTextCursorBlink ? 1 : 0;
    out->config_macosx_behaviors = io.ConfigMacOSXBehaviors ? 1 : 0;
    out->delta_time = io.DeltaTime;
    out->mouse_double_click_time = io.MouseDoubleClickTime;
    out->want_capture_mouse = io.WantCaptureMouse ? 1 : 0;
    out->style_alpha = style.Alpha;
    out->style_child_border_size = style.ChildBorderSize;
    out->style_font_scale_dpi = style.FontScaleDpi;
    out->style_input_text_cursor_size = style.InputTextCursorSize;
    out->style_item_spacing[0] = style.ItemSpacing.x;
    out->style_item_spacing[1] = style.ItemSpacing.y;
    out->style_window_padding[0] = style.WindowPadding.x;
    out->style_window_padding[1] = style.WindowPadding.y;
    out->style_frame_padding[0] = style.FramePadding.x;
    out->style_frame_padding[1] = style.FramePadding.y;
    out->style_scrollbar_size = style.ScrollbarSize;
    out->font_size = ImGui::GetFontSize();
    out->text_line_height = ImGui::GetTextLineHeight();
    out->text_line_height_with_spacing = ImGui::GetTextLineHeightWithSpacing();
    out->frame_height = ImGui::GetFrameHeight();
    out->frame_height_with_spacing = ImGui::GetFrameHeightWithSpacing();
    out->ellipsis_char = ImGui::GetFont() != nullptr ? static_cast<uint32_t>(ImGui::GetFont()->EllipsisChar) : 0u;
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window != nullptr)
    {
        out->window_inner_min[0] = window->InnerRect.Min.x;
        out->window_inner_min[1] = window->InnerRect.Min.y;
        out->window_inner_max[0] = window->InnerRect.Max.x;
        out->window_inner_max[1] = window->InnerRect.Max.y;
        out->window_scrollbar_x = window->ScrollbarX ? 1 : 0;
        out->window_scrollbar_y = window->ScrollbarY ? 1 : 0;
        out->viewport_id = window->Viewport != nullptr ? static_cast<uint32_t>(window->Viewport->ID) : 0u;
        if (window->DrawList != nullptr)
        {
            const ImVec4& clip = window->DrawList->_CmdHeader.ClipRect;
            out->clip_rect[0] = clip.x;
            out->clip_rect[1] = clip.y;
            out->clip_rect[2] = clip.z;
            out->clip_rect[3] = clip.w;
        }
    }
    out->nav_cursor_visible = g.NavCursorVisible ? 1 : 0;
    uint32_t at = 0;
    for (int i = 0; i < io.InputQueueCharacters.Size; i++)
    {
        at = AppendUtf8(out->text, sizeof(out->text), at, static_cast<uint32_t>(io.InputQueueCharacters[i]));
    }
    out->text_length = at;
    out->text[at] = '\0';

    out->mouse_pos[0] = io.MousePos.x;
    out->mouse_pos[1] = io.MousePos.y;
    out->mouse_delta[0] = io.MouseDelta.x;
    out->mouse_delta[1] = io.MouseDelta.y;
    out->mouse_wheel = io.MouseWheel;
    for (int button = 0; button < 3; button++)
    {
        out->mouse_clicked[button] = io.MouseClicked[button] ? 1 : 0;
        out->mouse_released[button] = io.MouseReleased[button] ? 1 : 0;
        out->mouse_clicked_pos[button][0] = io.MouseClickedPos[button].x;
        out->mouse_clicked_pos[button][1] = io.MouseClickedPos[button].y;
    }
    out->want_text_input = io.WantTextInput ? 1 : 0;
    if (window != nullptr)
    {
        out->window_id = static_cast<uint32_t>(window->ID);
        out->window_pos[0] = window->Pos.x;
        out->window_pos[1] = window->Pos.y;
        out->window_size[0] = window->Size.x;
        out->window_size[1] = window->Size.y;
    }
    out->hovered_window_id = g.HoveredWindow != nullptr ? static_cast<uint32_t>(g.HoveredWindow->ID) : 0u;
}

void UiSetWantCaptureMouse(void* /*user*/, int32_t want)
{
    if (Context() != nullptr)
    {
        ImGui::GetIO().WantCaptureMouse = want != 0;
    }
}

/* ------------------------------------------------------------------ child windows, popups, tooltips */

int32_t UiBeginChild(void* /*user*/, const char* title, float width, float height, int32_t child_flags, int32_t window_flags)
{
    return Context() != nullptr &&
                   ImGui::BeginChild(
                       title, ImVec2(width, height), static_cast<ImGuiChildFlags>(child_flags), static_cast<ImGuiWindowFlags>(window_flags))
             ? 1
             : 0;
}

void UiEndChild(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndChild();
    }
}

void UiBeginDisabled(void* /*user*/, int32_t disabled)
{
    if (Context() != nullptr)
    {
        ImGui::BeginDisabled(disabled != 0);
    }
}

void UiEndDisabled(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndDisabled();
    }
}

int32_t UiBeginPopup(void* /*user*/, const char* id, int32_t flags)
{
    return Context() != nullptr && ImGui::BeginPopup(id, flags) ? 1 : 0;
}

void UiEndPopup(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndPopup();
    }
}

int32_t UiBeginTooltip(void* /*user*/)
{
    return Context() != nullptr && ImGui::BeginTooltip() ? 1 : 0;
}

void UiEndTooltip(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndTooltip();
    }
}

void UiCloseCurrentPopup(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::CloseCurrentPopup();
    }
}

void UiOpenPopup(void* /*user*/, const char* id, int32_t flags)
{
    if (Context() != nullptr)
    {
        ImGui::OpenPopup(id, flags);
    }
}

int32_t UiIsPopupOpen(void* /*user*/, const char* id, int32_t flags)
{
    return Context() != nullptr && ImGui::IsPopupOpen(id, flags) ? 1 : 0;
}

/* ------------------------------------------------------------------ widgets */

int32_t UiButton(void* /*user*/, const char* label, float width, float height)
{
    return Context() != nullptr && ImGui::Button(label, ImVec2(width, height)) ? 1 : 0;
}

int32_t UiInvisibleButton(void* /*user*/, const char* label, float width, float height, int32_t flags)
{
    return Context() != nullptr && ImGui::InvisibleButton(label, ImVec2(width, height), static_cast<ImGuiButtonFlags>(flags)) ? 1 : 0;
}

int32_t UiInputText(void* /*user*/, const char* label, char* buf, uint32_t buf_size, int32_t flags, void* callback, void* user_data)
{
    if (Context() == nullptr || buf == nullptr)
    {
        return 0;
    }
    return ImGui::InputText(label,
                            buf,
                            static_cast<size_t>(buf_size),
                            static_cast<ImGuiInputTextFlags>(flags),
                            reinterpret_cast<ImGuiInputTextCallback>(callback),
                            user_data)
             ? 1
             : 0;
}

void UiTextUnformatted(void* /*user*/, const char* text, const char* text_end)
{
    if (Context() != nullptr)
    {
        ImGui::TextUnformatted(text, text_end);
    }
}

/* ------------------------------------------------------------------ layout and window setup */

void UiSameLine(void* /*user*/, float offset_from_start_x, float spacing)
{
    if (Context() != nullptr)
    {
        ImGui::SameLine(offset_from_start_x, spacing);
    }
}

void UiSetNextItemWidth(void* /*user*/, float width)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextItemWidth(width);
    }
}

void UiSetNextWindowContentSize(void* /*user*/, float width, float height)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextWindowContentSize(ImVec2(width, height));
    }
}

void UiSetNextWindowPos(void* /*user*/, float x, float y, int32_t cond, float pivot_x, float pivot_y)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextWindowPos(ImVec2(x, y), static_cast<ImGuiCond>(cond), ImVec2(pivot_x, pivot_y));
    }
}

void UiSetNextWindowSize(void* /*user*/, float width, float height, int32_t cond)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextWindowSize(ImVec2(width, height), static_cast<ImGuiCond>(cond));
    }
}

void UiSetNextWindowFocus(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextWindowFocus();
    }
}

void UiSetNextWindowBgAlpha(void* /*user*/, float alpha)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextWindowBgAlpha(alpha);
    }
}

void UiSetScrollHereY(void* /*user*/, float center_y_ratio)
{
    if (Context() != nullptr)
    {
        ImGui::SetScrollHereY(center_y_ratio);
    }
}

void UiSetScrollX(void* /*user*/, float value)
{
    if (Context() != nullptr)
    {
        ImGui::SetScrollX(value);
    }
}

void UiSetScrollY(void* /*user*/, float value)
{
    if (Context() != nullptr)
    {
        ImGui::SetScrollY(value);
    }
}

void UiSetCursorScreenPos(void* /*user*/, float x, float y)
{
    if (Context() != nullptr)
    {
        ImGui::SetCursorScreenPos(ImVec2(x, y));
    }
}

void UiSetKeyboardFocusHere(void* /*user*/, int32_t offset)
{
    if (Context() != nullptr)
    {
        ImGui::SetKeyboardFocusHere(offset);
    }
}

void UiSetWindowFocus(void* /*user*/, const char* name)
{
    if (Context() != nullptr)
    {
        ImGui::SetWindowFocus(name);
    }
}

void UiSetMouseCursor(void* /*user*/, int32_t cursor)
{
    if (Context() != nullptr)
    {
        ImGui::SetMouseCursor(static_cast<ImGuiMouseCursor>(cursor));
    }
}

void UiSetNextFrameWantCaptureKeyboard(void* /*user*/, int32_t want)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextFrameWantCaptureKeyboard(want != 0);
    }
}

void UiBringCurrentWindowToFront(void* /*user*/)
{
    if (Context() != nullptr && ImGui::GetCurrentWindow() != nullptr)
    {
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    }
}

/* ------------------------------------------------------------------ queries */

void UiGetContentRegionAvail(void* /*user*/, float* width, float* height)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetContentRegionAvail() : ImVec2(0.0f, 0.0f);
    if (width != nullptr)
    {
        *width = value.x;
    }
    if (height != nullptr)
    {
        *height = value.y;
    }
}

void UiGetCursorScreenPos(void* /*user*/, float* x, float* y)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetCursorScreenPos() : ImVec2(0.0f, 0.0f);
    if (x != nullptr)
    {
        *x = value.x;
    }
    if (y != nullptr)
    {
        *y = value.y;
    }
}

float UiGetScrollX(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetScrollX() : 0.0f;
}

float UiGetScrollY(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetScrollY() : 0.0f;
}

float UiGetScrollMaxY(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetScrollMaxY() : 0.0f;
}

void UiGetWindowPos(void* /*user*/, float* x, float* y)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetWindowPos() : ImVec2(0.0f, 0.0f);
    if (x != nullptr)
    {
        *x = value.x;
    }
    if (y != nullptr)
    {
        *y = value.y;
    }
}

void UiGetWindowSize(void* /*user*/, float* width, float* height)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetWindowSize() : ImVec2(0.0f, 0.0f);
    if (width != nullptr)
    {
        *width = value.x;
    }
    if (height != nullptr)
    {
        *height = value.y;
    }
}

float UiGetWindowWidth(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetWindowWidth() : 0.0f;
}

float UiGetFrameHeight(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetFrameHeight() : 0.0f;
}

float UiGetFrameHeightWithSpacing(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetFrameHeightWithSpacing() : 0.0f;
}

float UiGetTextLineHeightWithSpacing(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetTextLineHeightWithSpacing() : 0.0f;
}

float UiGetFontSize(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetFontSize() : 0.0f;
}

double UiGetTime(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetTime() : 0.0;
}

void UiGetWindowScrollbarRect(void* /*user*/, int32_t axis, float* x0, float* y0, float* x1, float* y1)
{
    if (Context() != nullptr && ImGui::GetCurrentWindow() != nullptr)
    {
        const ImRect rect = ImGui::GetWindowScrollbarRect(ImGui::GetCurrentWindow(), static_cast<ImGuiAxis>(axis));
        if (x0 != nullptr)
        {
            *x0 = rect.Min.x;
        }
        if (y0 != nullptr)
        {
            *y0 = rect.Min.y;
        }
        if (x1 != nullptr)
        {
            *x1 = rect.Max.x;
        }
        if (y1 != nullptr)
        {
            *y1 = rect.Max.y;
        }
    }
}

void UiCalcTextSize(
    void* /*user*/, const char* text, const char* text_end, int32_t hide_text_after_double_hash, float wrap_width, float* width, float* height)
{
    const ImVec2 value =
        Context() != nullptr ? ImGui::CalcTextSize(text, text_end, hide_text_after_double_hash != 0, wrap_width) : ImVec2(0.0f, 0.0f);
    if (width != nullptr)
    {
        *width = value.x;
    }
    if (height != nullptr)
    {
        *height = value.y;
    }
}

uint32_t UiGetColorU32Idx(void* /*user*/, int32_t idx, float alpha_mul)
{
    return Context() != nullptr ? static_cast<uint32_t>(ImGui::GetColorU32(static_cast<ImGuiCol>(idx), alpha_mul)) : 0u;
}

uint32_t UiGetColorU32Col(void* /*user*/, uint32_t col, float alpha_mul)
{
    return Context() != nullptr ? static_cast<uint32_t>(ImGui::GetColorU32(static_cast<ImU32>(col), alpha_mul)) : 0u;
}

void UiPushStyleColorVec4(void* /*user*/, int32_t idx, float r, float g, float b, float a)
{
    if (Context() != nullptr)
    {
        ImGui::PushStyleColor(static_cast<ImGuiCol>(idx), ImVec4(r, g, b, a));
    }
}

void UiPushStyleColorU32(void* /*user*/, int32_t idx, uint32_t col)
{
    if (Context() != nullptr)
    {
        ImGui::PushStyleColor(static_cast<ImGuiCol>(idx), static_cast<ImU32>(col));
    }
}

void UiPopStyleColor(void* /*user*/, int32_t count)
{
    if (Context() != nullptr)
    {
        ImGui::PopStyleColor(count);
    }
}

void UiPushStyleVarVec2(void* /*user*/, int32_t idx, float x, float y)
{
    if (Context() != nullptr)
    {
        ImGui::PushStyleVar(static_cast<ImGuiStyleVar>(idx), ImVec2(x, y));
    }
}

void UiPopStyleVar(void* /*user*/, int32_t count)
{
    if (Context() != nullptr)
    {
        ImGui::PopStyleVar(count);
    }
}

void UiPushID(void* /*user*/, int32_t id)
{
    if (Context() != nullptr)
    {
        ImGui::PushID(id);
    }
}

void UiPopID(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::PopID();
    }
}

/* ------------------------------------------------------------------ input queries */

int32_t UiIsItemClicked(void* /*user*/, int32_t button)
{
    return Context() != nullptr && ImGui::IsItemClicked(button) ? 1 : 0;
}

int32_t UiIsItemDeactivated(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsItemDeactivated() ? 1 : 0;
}

int32_t UiIsItemVisible(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsItemVisible() ? 1 : 0;
}

int32_t UiIsWindowAppearing(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsWindowAppearing() ? 1 : 0;
}

int32_t UiIsWindowFocused(void* /*user*/, int32_t flags)
{
    return Context() != nullptr && ImGui::IsWindowFocused(flags) ? 1 : 0;
}

int32_t UiIsWindowHovered(void* /*user*/, int32_t flags)
{
    return Context() != nullptr && ImGui::IsWindowHovered(flags) ? 1 : 0;
}

int32_t UiIsMouseClicked(void* /*user*/, int32_t button, int32_t repeat)
{
    return Context() != nullptr && ImGui::IsMouseClicked(button, repeat != 0) ? 1 : 0;
}

int32_t UiIsMouseDoubleClicked(void* /*user*/, int32_t button)
{
    return Context() != nullptr && ImGui::IsMouseDoubleClicked(button) ? 1 : 0;
}

int32_t UiIsMouseDown(void* /*user*/, int32_t button)
{
    return Context() != nullptr && ImGui::IsMouseDown(button) ? 1 : 0;
}

int32_t UiIsMouseReleased(void* /*user*/, int32_t button)
{
    return Context() != nullptr && ImGui::IsMouseReleased(button) ? 1 : 0;
}

int32_t UiIsMouseDragging(void* /*user*/, int32_t button, float lock_threshold)
{
    return Context() != nullptr && ImGui::IsMouseDragging(button, lock_threshold) ? 1 : 0;
}

void UiGetMouseDragDelta(void* /*user*/, int32_t button, float lock_threshold, float* dx, float* dy)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetMouseDragDelta(button, lock_threshold) : ImVec2(0.0f, 0.0f);
    if (dx != nullptr)
    {
        *dx = value.x;
    }
    if (dy != nullptr)
    {
        *dy = value.y;
    }
}

void UiResetMouseDragDelta(void* /*user*/, int32_t button)
{
    if (Context() != nullptr)
    {
        ImGui::ResetMouseDragDelta(button);
    }
}

int32_t UiIsMouseHoveringRect(void* /*user*/, float x0, float y0, float x1, float y1, int32_t clip)
{
    return Context() != nullptr && ImGui::IsMouseHoveringRect(ImVec2(x0, y0), ImVec2(x1, y1), clip != 0) ? 1 : 0;
}

void UiGetMousePos(void* /*user*/, float* x, float* y)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetMousePos() : ImVec2(0.0f, 0.0f);
    if (x != nullptr)
    {
        *x = value.x;
    }
    if (y != nullptr)
    {
        *y = value.y;
    }
}

int32_t UiIsKeyDown(void* /*user*/, int32_t key)
{
    return Context() != nullptr && ImGui::IsKeyDown(static_cast<ImGuiKey>(key)) ? 1 : 0;
}

int32_t UiIsKeyPressed(void* /*user*/, int32_t key, int32_t repeat)
{
    return Context() != nullptr && ImGui::IsKeyPressed(static_cast<ImGuiKey>(key), repeat != 0) ? 1 : 0;
}

int32_t UiIsKeyChordPressed(void* /*user*/, int32_t key_chord)
{
    return Context() != nullptr && ImGui::IsKeyChordPressed(key_chord) ? 1 : 0;
}

int32_t UiShortcut(void* /*user*/, int32_t key_chord, int32_t flags)
{
    return Context() != nullptr && ImGui::Shortcut(key_chord, static_cast<ImGuiInputFlags>(flags)) ? 1 : 0;
}

/* ------------------------------------------------------------------ draw list of the current window */

void UiDrawRectFilled(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float rounding, int32_t flags)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), col, rounding, static_cast<ImDrawFlags>(flags));
    }
}

void UiDrawRect(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float rounding, float thickness, int32_t flags)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), col, rounding, thickness, static_cast<ImDrawFlags>(flags));
    }
}

void UiDrawLine(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float thickness, int32_t flags)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), col, thickness, static_cast<ImDrawFlags>(flags));
    }
}

void UiDrawCircle(void* /*user*/, float cx, float cy, float radius, uint32_t col, int32_t segments, float thickness)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddCircle(ImVec2(cx, cy), radius, col, segments, thickness);
    }
}

void UiDrawCircleFilled(void* /*user*/, float cx, float cy, float radius, uint32_t col, int32_t segments)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddCircleFilled(ImVec2(cx, cy), radius, col, segments);
    }
}

void UiDrawTriangle(void* /*user*/, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t col, float thickness, int32_t flags)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddTriangle(ImVec2(x1, y1), ImVec2(x2, y2), ImVec2(x3, y3), col, thickness, static_cast<ImDrawFlags>(flags));
    }
}

void UiDrawText(void* /*user*/, float x, float y, uint32_t col, const char* text, const char* text_end)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddText(ImVec2(x, y), col, text, text_end);
    }
}

void UiDrawGlyph(void* /*user*/, float x, float y, float font_size, uint32_t col, uint32_t codepoint)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        char utf8[5] = {};
        const uint32_t length = AppendUtf8(utf8, sizeof(utf8), 0, codepoint);
        utf8[length] = '\0';
        draw->AddText(ImGui::GetFont(), font_size, ImVec2(x, y), col, utf8, utf8 + length);
    }
}

void UiPushClipRect(void* /*user*/, float x0, float y0, float x1, float y1, int32_t intersect_with_current)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->PushClipRect(ImVec2(x0, y0), ImVec2(x1, y1), intersect_with_current != 0);
    }
}

void UiPopClipRect(void* /*user*/)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->PopClipRect();
    }
}

/* ------------------------------------------------------------------ UI tunnel version 2 */

int32_t UiBeginWindow(void* /*user*/, const char* name, int32_t flags)
{
    return Context() != nullptr && ImGui::Begin(name, nullptr, static_cast<ImGuiWindowFlags>(flags)) ? 1 : 0;
}

void UiEndWindow(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::End();
    }
}

int32_t UiBeginPopupModal(void* /*user*/, const char* name, void* p_open, int32_t flags)
{
    return Context() != nullptr && ImGui::BeginPopupModal(name, static_cast<bool*>(p_open), static_cast<ImGuiWindowFlags>(flags)) ? 1 : 0;
}

int32_t UiBeginMenu(void* /*user*/, const char* label)
{
    return Context() != nullptr && ImGui::BeginMenu(label) ? 1 : 0;
}

void UiEndMenu(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndMenu();
    }
}

int32_t UiMenuItem(void* /*user*/, const char* label, const char* shortcut, int32_t* selected, int32_t enabled)
{
    if (Context() == nullptr)
    {
        return 0;
    }
    if (selected != nullptr)
    {
        bool value = *selected != 0;
        const bool clicked = ImGui::MenuItem(label, shortcut, &value, enabled != 0);
        *selected = value ? 1 : 0;
        return clicked ? 1 : 0;
    }
    return ImGui::MenuItem(label, shortcut, false, enabled != 0) ? 1 : 0;
}

void UiSeparator(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::Separator();
    }
}

void UiSpacing(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::Spacing();
    }
}

void UiDummy(void* /*user*/, float width, float height)
{
    if (Context() != nullptr)
    {
        ImGui::Dummy(ImVec2(width, height));
    }
}

void UiSetCursorPosX(void* /*user*/, float local_x)
{
    if (Context() != nullptr)
    {
        ImGui::SetCursorPosX(local_x);
    }
}

void UiSetItemDefaultFocus(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::SetItemDefaultFocus();
    }
}

int32_t UiIsItemHovered(void* /*user*/, int32_t flags)
{
    return Context() != nullptr && ImGui::IsItemHovered(flags) ? 1 : 0;
}

int32_t UiIsItemFocused(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsItemFocused() ? 1 : 0;
}

int32_t UiIsAnyItemActive(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsAnyItemActive() ? 1 : 0;
}

uint32_t UiGetHoveredID(void* /*user*/)
{
    return Context() != nullptr ? static_cast<uint32_t>(ImGui::GetHoveredID()) : 0u;
}

uint32_t UiGetID(void* /*user*/, const char* str)
{
    return Context() != nullptr ? static_cast<uint32_t>(ImGui::GetID(str)) : 0u;
}

void UiSetFocusID(void* /*user*/, uint32_t id)
{
    if (Context() != nullptr && ImGui::GetCurrentWindow() != nullptr)
    {
        ImGui::SetFocusID(static_cast<ImGuiID>(id), ImGui::GetCurrentWindow());
    }
}

void UiSetKeyOwner(void* /*user*/, int32_t key, uint32_t owner_id, int32_t flags)
{
    if (Context() != nullptr)
    {
        ImGui::SetKeyOwner(static_cast<ImGuiKey>(key), static_cast<ImGuiID>(owner_id), static_cast<ImGuiInputFlags>(flags));
    }
}

int32_t UiColorPicker4(void* /*user*/, const char* label, float col[4], int32_t flags, const float* ref_col)
{
    return Context() != nullptr && col != nullptr && ImGui::ColorPicker4(label, col, flags, ref_col) ? 1 : 0;
}

void UiImage(void* /*user*/, uint64_t texture_id, float width, float height, float u0, float v0, float u1, float v1)
{
    if (Context() == nullptr)
    {
        return;
    }
    if (texture_id == 0u)
    {
        ImGui::Dummy(ImVec2(width, height));
        return;
    }
    ImGui::Image(ImTextureRef(static_cast<ImTextureID>(texture_id)), ImVec2(width, height), ImVec2(u0, v0), ImVec2(u1, v1));
}

int32_t UiImageButton(void* /*user*/,
                      const char* label,
                      uint64_t texture_id,
                      float width,
                      float height,
                      float u0,
                      float v0,
                      float u1,
                      float v1,
                      const float bg_col[4],
                      const float tint_col[4])
{
    if (Context() == nullptr)
    {
        return 0;
    }
    const ImVec4 bg = bg_col != nullptr ? ImVec4(bg_col[0], bg_col[1], bg_col[2], bg_col[3]) : ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    const ImVec4 tint = tint_col != nullptr ? ImVec4(tint_col[0], tint_col[1], tint_col[2], tint_col[3]) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    if (texture_id == 0u)
    {
        const ImVec2 padding = ImGui::GetStyle().FramePadding;
        return ImGui::Button(label, ImVec2(width + padding.x * 2.0f, height + padding.y * 2.0f)) ? 1 : 0;
    }
    return ImGui::ImageButton(
               label, ImTextureRef(static_cast<ImTextureID>(texture_id)), ImVec2(width, height), ImVec2(u0, v0), ImVec2(u1, v1), bg, tint)
             ? 1
             : 0;
}

void UiPushFont(void* /*user*/, float font_size)
{
    if (Context() != nullptr)
    {
        ImGui::PushFont(nullptr, font_size);
    }
}

void UiPopFont(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::PopFont();
    }
}

void UiGetStyle(void* /*user*/, void* out_style, uint32_t size)
{
    if (Context() == nullptr || out_style == nullptr || size == 0u)
    {
        return;
    }
    const ImGuiStyle& style = ImGui::GetStyle();
    const uint32_t copy = size < static_cast<uint32_t>(sizeof(ImGuiStyle)) ? size : static_cast<uint32_t>(sizeof(ImGuiStyle));
    std::memcpy(out_style, &style, copy);
}

void UiDrawPolyline(void* /*user*/, const float* xy, int32_t count, uint32_t col, float thickness, int32_t flags)
{
    ImDrawList* draw = CurrentDrawList();
    if (draw == nullptr || xy == nullptr || count <= 0)
    {
        return;
    }
    ImVector<ImVec2> points;
    points.resize(count);
    for (int32_t i = 0; i < count; i++)
    {
        points[i] = ImVec2(xy[i * 2], xy[i * 2 + 1]);
    }
    draw->AddPolyline(points.Data, count, col, thickness, static_cast<ImDrawFlags>(flags));
}

void UiDrawChannelsSplit(void* /*user*/, int32_t count)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->ChannelsSplit(count);
    }
}

void UiDrawChannelsSetCurrent(void* /*user*/, int32_t channel)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->ChannelsSetCurrent(channel);
    }
}

void UiDrawChannelsMerge(void* /*user*/)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->ChannelsMerge();
    }
}

const distimgui_ui_tunnel g_ui_tunnel = {
    sizeof(distimgui_ui_tunnel),
    DISTIMGUI_UI_TUNNEL_VERSION,
    &UiGetFrameState,
    &UiSetWantCaptureMouse,
    &UiBeginChild,
    &UiEndChild,
    &UiBeginDisabled,
    &UiEndDisabled,
    &UiBeginPopup,
    &UiEndPopup,
    &UiBeginTooltip,
    &UiEndTooltip,
    &UiCloseCurrentPopup,
    &UiOpenPopup,
    &UiIsPopupOpen,
    &UiButton,
    &UiInvisibleButton,
    &UiInputText,
    &UiTextUnformatted,
    &UiSameLine,
    &UiSetNextItemWidth,
    &UiSetNextWindowContentSize,
    &UiSetNextWindowPos,
    &UiSetNextWindowSize,
    &UiSetNextWindowFocus,
    &UiSetNextWindowBgAlpha,
    &UiSetScrollHereY,
    &UiSetScrollX,
    &UiSetScrollY,
    &UiSetCursorScreenPos,
    &UiSetKeyboardFocusHere,
    &UiSetWindowFocus,
    &UiSetMouseCursor,
    &UiSetNextFrameWantCaptureKeyboard,
    &UiBringCurrentWindowToFront,
    &UiGetContentRegionAvail,
    &UiGetCursorScreenPos,
    &UiGetScrollX,
    &UiGetScrollY,
    &UiGetScrollMaxY,
    &UiGetWindowPos,
    &UiGetWindowSize,
    &UiGetWindowWidth,
    &UiGetFrameHeight,
    &UiGetFrameHeightWithSpacing,
    &UiGetTextLineHeightWithSpacing,
    &UiGetFontSize,
    &UiGetTime,
    &UiGetWindowScrollbarRect,
    &UiCalcTextSize,
    &UiGetColorU32Idx,
    &UiGetColorU32Col,
    &UiPushStyleColorVec4,
    &UiPushStyleColorU32,
    &UiPopStyleColor,
    &UiPushStyleVarVec2,
    &UiPopStyleVar,
    &UiPushID,
    &UiPopID,
    &UiIsItemClicked,
    &UiIsItemDeactivated,
    &UiIsItemVisible,
    &UiIsWindowAppearing,
    &UiIsWindowFocused,
    &UiIsWindowHovered,
    &UiIsMouseClicked,
    &UiIsMouseDoubleClicked,
    &UiIsMouseDown,
    &UiIsMouseReleased,
    &UiIsMouseDragging,
    &UiGetMouseDragDelta,
    &UiResetMouseDragDelta,
    &UiIsMouseHoveringRect,
    &UiGetMousePos,
    &UiIsKeyDown,
    &UiIsKeyPressed,
    &UiIsKeyChordPressed,
    &UiShortcut,
    &UiDrawRectFilled,
    &UiDrawRect,
    &UiDrawLine,
    &UiDrawCircle,
    &UiDrawCircleFilled,
    &UiDrawTriangle,
    &UiDrawText,
    &UiDrawGlyph,
    &UiPushClipRect,
    &UiPopClipRect,
    &UiBeginWindow,
    &UiEndWindow,
    &UiBeginPopupModal,
    &UiBeginMenu,
    &UiEndMenu,
    &UiMenuItem,
    &UiSeparator,
    &UiSpacing,
    &UiDummy,
    &UiSetCursorPosX,
    &UiSetItemDefaultFocus,
    &UiIsItemHovered,
    &UiIsItemFocused,
    &UiIsAnyItemActive,
    &UiGetHoveredID,
    &UiGetID,
    &UiSetFocusID,
    &UiSetKeyOwner,
    &UiColorPicker4,
    &UiImage,
    &UiImageButton,
    &UiPushFont,
    &UiPopFont,
    &UiGetStyle,
    &UiDrawPolyline,
    &UiDrawChannelsSplit,
    &UiDrawChannelsSetCurrent,
    &UiDrawChannelsMerge,
};
}  // namespace

extern "C" const distimgui_ui_tunnel* distimgui_host_ui_tunnel(void)
{
    return &g_ui_tunnel;
}
