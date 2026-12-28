// Host implementation of the UI tunnel (host services version 5, UI tunnel version 6): runs the
// Dear ImGui operations a third-party widget plugin calls through the tunnel on the host's own
// context and current window.

#include "imgui.h"
#include "imgui_internal.h"

#include "host/distimgui_host_services.h"
#include "host/distimgui_ui_tunnel.h"

#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
ImGuiContext* Context()
{
    return ImGui::GetCurrentContext();
}

std::vector<std::unique_ptr<std::vector<unsigned char>>> g_font_data;
std::vector<std::vector<ImWchar>> g_font_ranges;
std::vector<ImFont*> g_fonts;
std::unordered_map<ImGuiID, std::vector<char>> g_input_texts;
ImGuiID g_last_input_text = 0;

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
    // Plugins built against an older UI tunnel pass an older (smaller) structure. Only write the
    // bytes the caller knows about, keeping appended fields optional.
    const uint32_t caller_size = out->struct_size;
    const uint32_t write_size = caller_size != 0u && caller_size < sizeof(*out) ? caller_size : static_cast<uint32_t>(sizeof(*out));
    distimgui_ui_frame_state state;
    std::memset(&state, 0, sizeof(state));
    state.struct_size = sizeof(state);
    if (Context() == nullptr)
    {
        std::memcpy(out, &state, write_size);
        return;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const ImGuiStyle& style = ImGui::GetStyle();
    const ImGuiContext& g = *GImGui;
    state.config_input_text_cursor_blink = io.ConfigInputTextCursorBlink ? 1 : 0;
    state.config_macosx_behaviors = io.ConfigMacOSXBehaviors ? 1 : 0;
    state.delta_time = io.DeltaTime;
    state.mouse_double_click_time = io.MouseDoubleClickTime;
    state.want_capture_mouse = io.WantCaptureMouse ? 1 : 0;
    state.style_alpha = style.Alpha;
    state.style_child_border_size = style.ChildBorderSize;
    state.style_font_scale_dpi = style.FontScaleDpi;
    state.style_input_text_cursor_size = style.InputTextCursorSize;
    state.style_item_spacing[0] = style.ItemSpacing.x;
    state.style_item_spacing[1] = style.ItemSpacing.y;
    state.style_window_padding[0] = style.WindowPadding.x;
    state.style_window_padding[1] = style.WindowPadding.y;
    state.style_frame_padding[0] = style.FramePadding.x;
    state.style_frame_padding[1] = style.FramePadding.y;
    state.style_scrollbar_size = style.ScrollbarSize;
    state.font_size = ImGui::GetFontSize();
    state.text_line_height = ImGui::GetTextLineHeight();
    state.text_line_height_with_spacing = ImGui::GetTextLineHeightWithSpacing();
    state.frame_height = ImGui::GetFrameHeight();
    state.frame_height_with_spacing = ImGui::GetFrameHeightWithSpacing();
    state.ellipsis_char = ImGui::GetFont() != nullptr ? static_cast<uint32_t>(ImGui::GetFont()->EllipsisChar) : 0u;
    ImGuiWindow* window = ImGui::GetCurrentWindowRead();
    if (window != nullptr)
    {
        state.window_inner_min[0] = window->InnerRect.Min.x;
        state.window_inner_min[1] = window->InnerRect.Min.y;
        state.window_inner_max[0] = window->InnerRect.Max.x;
        state.window_inner_max[1] = window->InnerRect.Max.y;
        state.window_scrollbar_x = window->ScrollbarX ? 1 : 0;
        state.window_scrollbar_y = window->ScrollbarY ? 1 : 0;
        state.viewport_id = window->Viewport != nullptr ? static_cast<uint32_t>(window->Viewport->ID) : 0u;
        if (window->DrawList != nullptr)
        {
            const ImVec4& clip = window->DrawList->_CmdHeader.ClipRect;
            state.clip_rect[0] = clip.x;
            state.clip_rect[1] = clip.y;
            state.clip_rect[2] = clip.z;
            state.clip_rect[3] = clip.w;
        }
    }
    state.nav_cursor_visible = g.NavCursorVisible ? 1 : 0;
    uint32_t at = 0;
    for (int i = 0; i < io.InputQueueCharacters.Size; i++)
    {
        at = AppendUtf8(state.text, sizeof(state.text), at, static_cast<uint32_t>(io.InputQueueCharacters[i]));
    }
    state.text_length = at;
    state.text[at] = '\0';

    state.mouse_pos[0] = io.MousePos.x;
    state.mouse_pos[1] = io.MousePos.y;
    state.mouse_delta[0] = io.MouseDelta.x;
    state.mouse_delta[1] = io.MouseDelta.y;
    state.mouse_wheel = io.MouseWheel;
    for (int button = 0; button < 3; button++)
    {
        state.mouse_clicked[button] = io.MouseClicked[button] ? 1 : 0;
        state.mouse_released[button] = io.MouseReleased[button] ? 1 : 0;
        state.mouse_clicked_pos[button][0] = io.MouseClickedPos[button].x;
        state.mouse_clicked_pos[button][1] = io.MouseClickedPos[button].y;
    }
    state.want_text_input = io.WantTextInput ? 1 : 0;
    if (window != nullptr)
    {
        state.window_id = static_cast<uint32_t>(window->ID);
        state.window_pos[0] = window->Pos.x;
        state.window_pos[1] = window->Pos.y;
        state.window_size[0] = window->Size.x;
        state.window_size[1] = window->Size.y;
    }
    state.hovered_window_id = g.HoveredWindow != nullptr ? static_cast<uint32_t>(g.HoveredWindow->ID) : 0u;
    state.config_flags = static_cast<uint32_t>(io.ConfigFlags);
    state.backend_flags = static_cast<uint32_t>(io.BackendFlags);
    state.key_shift = io.KeyShift ? 1 : 0;
    state.active_id = static_cast<uint32_t>(g.ActiveId);
    if (window != nullptr)
    {
        state.window_deco_inner_y1 = window->DecoInnerSizeY1;
        state.window_deco_outer_y1 = window->DecoOuterSizeY1;
        state.window_scroll[0] = window->Scroll.x;
        state.window_scroll[1] = window->Scroll.y;
        state.window_scroll_max[0] = window->ScrollMax.x;
        state.window_scroll_max[1] = window->ScrollMax.y;
        state.window_work_rect[0] = window->WorkRect.Min.x;
        state.window_work_rect[1] = window->WorkRect.Min.y;
        state.window_work_rect[2] = window->WorkRect.Max.x;
        state.window_work_rect[3] = window->WorkRect.Max.y;
    }
    // Version 6 additions.
    const ImVec2 cursor_screen = ImGui::GetCursorScreenPos();
    const ImVec2 cursor = ImGui::GetCursorPos();
    state.cursor_screen_pos[0] = cursor_screen.x;
    state.cursor_screen_pos[1] = cursor_screen.y;
    state.cursor_pos[0] = cursor.x;
    state.cursor_pos[1] = cursor.y;
    if (window != nullptr)
    {
        state.content_region_rect[0] = window->ContentRegionRect.Min.x;
        state.content_region_rect[1] = window->ContentRegionRect.Min.y;
        state.content_region_rect[2] = window->ContentRegionRect.Max.x;
        state.content_region_rect[3] = window->ContentRegionRect.Max.y;
    }
    state.last_active_id = static_cast<uint32_t>(g.LastActiveId);
    state.nav_id = static_cast<uint32_t>(g.NavId);
    state.key_ctrl = io.KeyCtrl ? 1 : 0;
    state.key_alt = io.KeyAlt ? 1 : 0;
    state.key_super = io.KeySuper ? 1 : 0;
    state.config_viewports_no_decoration = io.ConfigViewportsNoDecoration ? 1 : 0;
    std::memcpy(out, &state, write_size);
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

int32_t UiInputText(void* /*user*/, const char* label, const char* initial_text, int32_t flags)
{
    if (Context() == nullptr || label == nullptr)
    {
        return 0;
    }
    const ImGuiID id = ImGui::GetID(label);
    std::vector<char>& buffer = g_input_texts[id];
    const char* initial = initial_text != nullptr ? initial_text : "";
    const size_t initial_length = std::strlen(initial);
    const size_t wanted = initial_length + 256u;
    if (buffer.empty() || buffer.size() < wanted)
    {
        buffer.resize(wanted, 0);
    }
    if (ImGui::GetActiveID() != id)
    {
        std::memset(buffer.data(), 0, buffer.size());
        std::memcpy(buffer.data(), initial, initial_length);
    }
    ImGuiInputTextFlags clean_flags = static_cast<ImGuiInputTextFlags>(flags);
    clean_flags &= ~(ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory |
                     ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_CallbackCharFilter | ImGuiInputTextFlags_CallbackEdit);
    const bool changed = ImGui::InputText(label, buffer.data(), buffer.size(), clean_flags, nullptr, nullptr);
    g_last_input_text = id;
    return changed ? 1 : 0;
}

const char* UiInputTextResult(void* /*user*/, uint32_t* out_length)
{
    auto found = g_input_texts.find(g_last_input_text);
    if (found == g_input_texts.end() || found->second.empty())
    {
        if (out_length != nullptr)
        {
            *out_length = 0u;
        }
        return "";
    }
    const uint32_t length = static_cast<uint32_t>(std::strlen(found->second.data()));
    if (out_length != nullptr)
    {
        *out_length = length;
    }
    return found->second.data();
}

void UiInputTextClear(void* /*user*/)
{
    g_input_texts.clear();
    g_last_input_text = 0u;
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

int32_t UiMenuItem(void* /*user*/, const char* label, const char* shortcut, int32_t selected, int32_t enabled)
{
    if (Context() == nullptr)
    {
        return 0;
    }
    bool value = selected != 0;
    const bool clicked = ImGui::MenuItem(label, shortcut, selected != 0 ? &value : nullptr, enabled != 0);
    return (clicked ? 1 : 0) | (value ? 2 : 0);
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

distimgui_color_rgba
UiColorPicker4(void* /*user*/, const char* label, distimgui_color_rgba col, int32_t flags, distimgui_color_rgba ref_col, int32_t has_ref)
{
    float values[4] = {col.r, col.g, col.b, col.a};
    float reference[4] = {ref_col.r, ref_col.g, ref_col.b, ref_col.a};
    if (Context() != nullptr)
    {
        ImGui::ColorPicker4(label, values, flags, has_ref != 0 ? reference : nullptr);
    }
    distimgui_color_rgba result;
    result.r = values[0];
    result.g = values[1];
    result.b = values[2];
    result.a = values[3];
    return result;
}

void UiImage(void* /*user*/, uint64_t texture_id, float width, float height, float u0, float v0, float u1, float v1)
{
    if (Context() == nullptr)
    {
        return;
    }
    ImTextureData* tex = reinterpret_cast<ImTextureData*>(static_cast<uintptr_t>(texture_id));
    if (tex == nullptr)
    {
        ImGui::Dummy(ImVec2(width, height));
        return;
    }
    ImGui::Image(tex->GetTexRef(), ImVec2(width, height), ImVec2(u0, v0), ImVec2(u1, v1));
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
    ImTextureData* tex = reinterpret_cast<ImTextureData*>(static_cast<uintptr_t>(texture_id));
    if (tex == nullptr)
    {
        const ImVec2 padding = ImGui::GetStyle().FramePadding;
        return ImGui::Button(label, ImVec2(width + padding.x * 2.0f, height + padding.y * 2.0f)) ? 1 : 0;
    }
    return ImGui::ImageButton(label, tex->GetTexRef(), ImVec2(width, height), ImVec2(u0, v0), ImVec2(u1, v1), bg, tint) ? 1 : 0;
}

void UiPushFont(void* /*user*/, float font_size)
{
    if (Context() != nullptr)
    {
        ImGui::PushFont(nullptr, font_size);
    }
}

uint64_t UiFontAddFromMemory(void* /*user*/, const void* data, uint32_t size, float size_pixels, const char* name)
{
    if (Context() == nullptr || data == nullptr || size == 0u)
    {
        return 0u;
    }
    ImGuiIO& io = ImGui::GetIO();
    if (io.Fonts == nullptr)
    {
        return 0u;
    }
    std::unique_ptr<std::vector<unsigned char>> copy(new std::vector<unsigned char>(size));
    std::memcpy(copy->data(), data, size);
    ImFontConfig config;
    std::snprintf(config.Name, sizeof(config.Name), "%s", name != nullptr ? name : "");
    config.FontDataOwnedByAtlas = false;
    ImFont* font = io.Fonts->AddFontFromMemoryTTF(copy->data(), static_cast<int>(copy->size()), size_pixels, &config);
    if (font == nullptr)
    {
        return 0u;
    }
    g_font_data.push_back(std::move(copy));
    g_font_ranges.emplace_back();
    g_fonts.push_back(font);
    return static_cast<uint64_t>(g_fonts.size());
}

uint64_t UiFontAddFromMemoryGlyphs(
    void* /*user*/, const void* data, uint32_t size, float size_pixels, const char* name, const uint32_t* range_pairs, uint32_t range_count)
{
    if (Context() == nullptr || data == nullptr || size == 0u)
    {
        return 0u;
    }
    ImGuiIO& io = ImGui::GetIO();
    if (io.Fonts == nullptr)
    {
        return 0u;
    }
    std::vector<ImWchar> ranges;
    if (range_pairs != nullptr && range_count > 0u)
    {
        ranges.reserve(static_cast<size_t>(range_count) * 2u + 1u);
        for (uint32_t i = 0; i < range_count; i++)
        {
            const uint32_t start = range_pairs[i * 2u];
            const uint32_t end = range_pairs[i * 2u + 1u];
            if (start == 0u || start > 0xFFFFu)
            {
                continue;
            }
            const uint32_t clamped_end = end > 0xFFFFu ? 0xFFFFu : end;
            if (clamped_end < start)
            {
                continue;
            }
            ranges.push_back(static_cast<ImWchar>(start));
            ranges.push_back(static_cast<ImWchar>(clamped_end));
        }
        ranges.push_back(0);
    }
    std::unique_ptr<std::vector<unsigned char>> copy(new std::vector<unsigned char>(size));
    std::memcpy(copy->data(), data, size);
    ImFontConfig config;
    std::snprintf(config.Name, sizeof(config.Name), "%s", name != nullptr ? name : "");
    config.FontDataOwnedByAtlas = false;
    ImFont* font = io.Fonts->AddFontFromMemoryTTF(
        copy->data(), static_cast<int>(copy->size()), size_pixels, &config, ranges.size() > 1u ? ranges.data() : nullptr);
    if (font == nullptr)
    {
        return 0u;
    }
    g_font_data.push_back(std::move(copy));
    g_font_ranges.push_back(std::move(ranges));
    g_fonts.push_back(font);
    return static_cast<uint64_t>(g_fonts.size());
}

void UiPushFontId(void* /*user*/, uint64_t font_id, float font_size)
{
    if (Context() == nullptr)
    {
        return;
    }
    ImFont* font = nullptr;
    if (font_id != 0u && font_id <= static_cast<uint64_t>(g_fonts.size()))
    {
        font = g_fonts[static_cast<size_t>(font_id - 1u)];
    }
    ImGui::PushFont(font, font_size);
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

distimgui_int_result UiCheckbox(void* /*user*/, const char* label, int32_t value)
{
    distimgui_int_result result = {value != 0 ? 1 : 0, 0};
    if (Context() == nullptr)
    {
        return result;
    }
    bool checked = value != 0;
    result.changed = ImGui::Checkbox(label, &checked) ? 1 : 0;
    result.value = checked ? 1 : 0;
    return result;
}

distimgui_float_result UiInputFloat(void* /*user*/, const char* label, float value, float step, float step_fast, const char* format, int32_t flags)
{
    distimgui_float_result result = {value, 0};
    if (Context() == nullptr)
    {
        return result;
    }
    float current = value;
    result.changed = ImGui::InputFloat(label, &current, step, step_fast, format, static_cast<ImGuiInputTextFlags>(flags)) ? 1 : 0;
    result.value = current;
    return result;
}

distimgui_int_result UiInputInt(void* /*user*/, const char* label, int32_t value, int32_t step, int32_t step_fast, int32_t flags)
{
    distimgui_int_result result = {value, 0};
    if (Context() == nullptr)
    {
        return result;
    }
    int current = value;
    result.changed = ImGui::InputInt(label, &current, step, step_fast, static_cast<ImGuiInputTextFlags>(flags)) ? 1 : 0;
    result.value = current;
    return result;
}

distimgui_int_result
UiDragInt(void* /*user*/, const char* label, int32_t value, float speed, int32_t min_value, int32_t max_value, const char* format, int32_t flags)
{
    distimgui_int_result result = {value, 0};
    if (Context() == nullptr)
    {
        return result;
    }
    int current = value;
    result.changed = ImGui::DragInt(label, &current, speed, min_value, max_value, format, static_cast<ImGuiSliderFlags>(flags)) ? 1 : 0;
    result.value = current;
    return result;
}

distimgui_float4_result UiDragFloatN(void* /*user*/,
                                     const char* label,
                                     int32_t components,
                                     float v0,
                                     float v1,
                                     float v2,
                                     float v3,
                                     float speed,
                                     float min_value,
                                     float max_value,
                                     const char* format,
                                     int32_t flags)
{
    distimgui_float4_result result = {{v0, v1, v2, v3}, 0};
    if (Context() == nullptr)
    {
        return result;
    }
    float values[4] = {v0, v1, v2, v3};
    const ImGuiSliderFlags slider_flags = static_cast<ImGuiSliderFlags>(flags);
    bool changed = false;
    if (components == 2)
    {
        changed = ImGui::DragFloat2(label, values, speed, min_value, max_value, format, slider_flags);
    }
    else if (components == 3)
    {
        changed = ImGui::DragFloat3(label, values, speed, min_value, max_value, format, slider_flags);
    }
    else
    {
        changed = ImGui::DragFloat4(label, values, speed, min_value, max_value, format, slider_flags);
    }
    result.changed = changed ? 1 : 0;
    for (int i = 0; i < 4; i++)
    {
        result.value[i] = values[i];
    }
    return result;
}

/* ------------------------------------------------------------------ UI tunnel version 4 */

distimgui_color_rgba UiGetStyleColorVec4(void* /*user*/, int32_t idx)
{
    distimgui_color_rgba result = {0.0f, 0.0f, 0.0f, 0.0f};
    if (Context() != nullptr && idx >= 0 && idx < ImGuiCol_COUNT)
    {
        const ImVec4& color = ImGui::GetStyle().Colors[idx];
        result.r = color.x;
        result.g = color.y;
        result.b = color.z;
        result.a = color.w;
    }
    return result;
}

float UiGetFontBakedAscent(void* /*user*/)
{
    if (Context() == nullptr)
    {
        return 0.0f;
    }
    ImFontBaked* baked = ImGui::GetFontBaked();
    return baked != nullptr ? baked->Ascent : 0.0f;
}

uint64_t UiGetFontAtlasTexture(void* /*user*/)
{
    if (Context() == nullptr || ImGui::GetIO().Fonts == nullptr)
    {
        return 0u;
    }
    const ImTextureRef& ref = ImGui::GetIO().Fonts->TexRef;
    if (ref._TexData != nullptr)
    {
        return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(ref._TexData));
    }
    return static_cast<uint64_t>(ref._TexID);
}

ImFont* HostFontFromId(uint64_t font_id)
{
    if (font_id != 0u && font_id <= static_cast<uint64_t>(g_fonts.size()))
    {
        return g_fonts[static_cast<size_t>(font_id - 1u)];
    }
    return ImGui::GetFont();
}

distimgui_text_size
UiFontCalcTextSize(void* /*user*/, uint64_t font_id, float size, float max_width, float wrap_width, const char* text, int32_t text_length)
{
    distimgui_text_size result = {0.0f, 0.0f, -1};
    if (Context() == nullptr)
    {
        return result;
    }
    ImFont* font = HostFontFromId(font_id);
    if (font == nullptr)
    {
        return result;
    }
    const char* begin = text != nullptr ? text : "";
    const char* end = text_length >= 0 ? begin + text_length : nullptr;
    const char* remaining = nullptr;
    const ImVec2 measured = font->CalcTextSizeA(size, max_width, wrap_width, begin, end, &remaining);
    result.width = measured.x;
    result.height = measured.y;
    result.remaining_offset = remaining != nullptr && text != nullptr ? static_cast<int32_t>(remaining - text) : -1;
    return result;
}

int32_t UiFontCalcWordWrapPosition(void* /*user*/, uint64_t font_id, float size, const char* text, int32_t text_length, float wrap_width)
{
    if (Context() == nullptr || text == nullptr)
    {
        return 0;
    }
    ImFont* font = HostFontFromId(font_id);
    if (font == nullptr)
    {
        return 0;
    }
    const char* end = text_length >= 0 ? text + text_length : nullptr;
    const char* position = font->CalcWordWrapPosition(size, text, end, wrap_width);
    return position != nullptr ? static_cast<int32_t>(position - text) : 0;
}

int32_t UiStateGetInt(void* /*user*/, uint32_t key, int32_t default_value)
{
    ImGuiStorage* storage = Context() != nullptr ? ImGui::GetStateStorage() : nullptr;
    return storage != nullptr ? storage->GetInt(static_cast<ImGuiID>(key), default_value) : default_value;
}

void UiStateSetInt(void* /*user*/, uint32_t key, int32_t value)
{
    ImGuiStorage* storage = Context() != nullptr ? ImGui::GetStateStorage() : nullptr;
    if (storage != nullptr)
    {
        storage->SetInt(static_cast<ImGuiID>(key), value);
    }
}

int32_t UiStateGetBool(void* /*user*/, uint32_t key, int32_t default_value)
{
    ImGuiStorage* storage = Context() != nullptr ? ImGui::GetStateStorage() : nullptr;
    return storage != nullptr ? (storage->GetBool(static_cast<ImGuiID>(key), default_value != 0) ? 1 : 0) : default_value;
}

void UiStateSetBool(void* /*user*/, uint32_t key, int32_t value)
{
    ImGuiStorage* storage = Context() != nullptr ? ImGui::GetStateStorage() : nullptr;
    if (storage != nullptr)
    {
        storage->SetBool(static_cast<ImGuiID>(key), value != 0);
    }
}

float UiStateGetFloat(void* /*user*/, uint32_t key, float default_value)
{
    ImGuiStorage* storage = Context() != nullptr ? ImGui::GetStateStorage() : nullptr;
    return storage != nullptr ? storage->GetFloat(static_cast<ImGuiID>(key), default_value) : default_value;
}

void UiStateSetFloat(void* /*user*/, uint32_t key, float value)
{
    ImGuiStorage* storage = Context() != nullptr ? ImGui::GetStateStorage() : nullptr;
    if (storage != nullptr)
    {
        storage->SetFloat(static_cast<ImGuiID>(key), value);
    }
}

void UiGetCursorPos(void* /*user*/, float* x, float* y)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetCursorPos() : ImVec2(0.0f, 0.0f);
    if (x != nullptr)
    {
        *x = value.x;
    }
    if (y != nullptr)
    {
        *y = value.y;
    }
}

float UiGetCursorPosX(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetCursorPosX() : 0.0f;
}

float UiGetCursorPosY(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetCursorPosY() : 0.0f;
}

void UiGetItemRectMin(void* /*user*/, float* x, float* y)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetItemRectMin() : ImVec2(0.0f, 0.0f);
    if (x != nullptr)
    {
        *x = value.x;
    }
    if (y != nullptr)
    {
        *y = value.y;
    }
}

void UiGetItemRectMax(void* /*user*/, float* x, float* y)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetItemRectMax() : ImVec2(0.0f, 0.0f);
    if (x != nullptr)
    {
        *x = value.x;
    }
    if (y != nullptr)
    {
        *y = value.y;
    }
}

void UiGetItemRectSize(void* /*user*/, float* width, float* height)
{
    const ImVec2 value = Context() != nullptr ? ImGui::GetItemRectSize() : ImVec2(0.0f, 0.0f);
    if (width != nullptr)
    {
        *width = value.x;
    }
    if (height != nullptr)
    {
        *height = value.y;
    }
}

uint32_t UiGetItemID(void* /*user*/)
{
    return Context() != nullptr ? static_cast<uint32_t>(ImGui::GetItemID()) : 0u;
}

int32_t UiGetFrameCount(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetFrameCount() : 0;
}

int32_t UiGetMouseClickedCount(void* /*user*/, int32_t button)
{
    return Context() != nullptr ? ImGui::GetMouseClickedCount(button) : 0;
}

int32_t UiIsAnyItemHovered(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsAnyItemHovered() ? 1 : 0;
}

int32_t UiIsItemActive(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsItemActive() ? 1 : 0;
}

int32_t UiIsMousePosValid(void* /*user*/, float x, float y)
{
    if (Context() == nullptr)
    {
        return 0;
    }
    ImVec2 position(x, y);
    return ImGui::IsMousePosValid(&position) ? 1 : 0;
}

int32_t UiIsRectVisible(void* /*user*/, float x0, float y0, float x1, float y1)
{
    return Context() != nullptr && ImGui::IsRectVisible(ImVec2(x0, y0), ImVec2(x1, y1)) ? 1 : 0;
}

int32_t UiIsMouseDragPastThreshold(void* /*user*/, int32_t button, float threshold)
{
    return Context() != nullptr && ImGui::IsMouseDragPastThreshold(button, threshold) ? 1 : 0;
}

int32_t UiIsKeyChordPressedEx(void* /*user*/, int32_t key_chord, int32_t flags, uint32_t owner_id)
{
    return Context() != nullptr && ImGui::IsKeyChordPressed(key_chord, static_cast<ImGuiInputFlags>(flags), static_cast<ImGuiID>(owner_id)) ? 1 : 0;
}

float UiGetTextLineHeight(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetTextLineHeight() : 0.0f;
}

float UiGetWindowHeight(void* /*user*/)
{
    return Context() != nullptr ? ImGui::GetWindowHeight() : 0.0f;
}

int32_t UiButtonBehavior(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t id, int32_t flags)
{
    if (Context() == nullptr)
    {
        return 0;
    }
    bool hovered = false;
    bool held = false;
    const bool pressed = ImGui::ButtonBehavior(
        ImRect(ImVec2(x0, y0), ImVec2(x1, y1)), static_cast<ImGuiID>(id), &hovered, &held, static_cast<ImGuiButtonFlags>(flags));
    return (pressed ? 1 : 0) | (hovered ? 2 : 0) | (held ? 4 : 0);
}

int32_t UiItemAdd(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t id, int32_t extra_flags)
{
    return Context() != nullptr &&
                   ImGui::ItemAdd(ImRect(ImVec2(x0, y0), ImVec2(x1, y1)), static_cast<ImGuiID>(id), nullptr, static_cast<ImGuiItemFlags>(extra_flags))
             ? 1
             : 0;
}

void UiSetActiveID(void* /*user*/, uint32_t id)
{
    if (Context() != nullptr && ImGui::GetCurrentWindow() != nullptr)
    {
        ImGui::SetActiveID(static_cast<ImGuiID>(id), ImGui::GetCurrentWindow());
    }
}

void UiClearActiveID(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::ClearActiveID();
    }
}

void UiKeepAliveID(void* /*user*/, uint32_t id)
{
    if (Context() != nullptr)
    {
        ImGui::KeepAliveID(static_cast<ImGuiID>(id));
    }
}

void UiFocusCurrentWindow(void* /*user*/, int32_t flags)
{
    if (Context() != nullptr && ImGui::GetCurrentWindow() != nullptr)
    {
        ImGui::FocusWindow(ImGui::GetCurrentWindow(), static_cast<ImGuiFocusRequestFlags>(flags));
    }
}

void UiErrorLog(void* /*user*/, const char* text)
{
    if (Context() != nullptr)
    {
        ImGui::ErrorLog(text != nullptr ? text : "");
    }
}

void UiRenderArrow(void* /*user*/, float x, float y, uint32_t col, int32_t dir, float scale)
{
    ImDrawList* draw = CurrentDrawList();
    if (draw != nullptr)
    {
        ImGui::RenderArrow(draw, ImVec2(x, y), col, static_cast<ImGuiDir>(dir), scale);
    }
}

int32_t UiBeginCombo(void* /*user*/, const char* label, const char* preview, int32_t flags)
{
    return Context() != nullptr && ImGui::BeginCombo(label, preview, static_cast<ImGuiComboFlags>(flags)) ? 1 : 0;
}

void UiEndCombo(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndCombo();
    }
}

int32_t UiBeginTabBar(void* /*user*/, const char* str_id, int32_t flags)
{
    return Context() != nullptr && ImGui::BeginTabBar(str_id, static_cast<ImGuiTabBarFlags>(flags)) ? 1 : 0;
}

void UiEndTabBar(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndTabBar();
    }
}

int32_t UiBeginTabItem(void* /*user*/, const char* label, int32_t p_open_value, int32_t has_p_open, int32_t flags)
{
    if (Context() == nullptr)
    {
        return 0;
    }
    bool p_open = p_open_value != 0;
    const bool open = ImGui::BeginTabItem(label, has_p_open != 0 ? &p_open : nullptr, static_cast<ImGuiTabItemFlags>(flags));
    return (open ? 1 : 0) | (p_open ? 2 : 0);
}

void UiEndTabItem(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndTabItem();
    }
}

int32_t UiTabItemButton(void* /*user*/, const char* label, int32_t flags)
{
    return Context() != nullptr && ImGui::TabItemButton(label, static_cast<ImGuiTabItemFlags>(flags)) ? 1 : 0;
}

int32_t UiBeginTable(void* /*user*/, const char* str_id, int32_t columns, int32_t flags, float outer_w, float outer_h, float inner_width)
{
    return Context() != nullptr && ImGui::BeginTable(str_id, columns, static_cast<ImGuiTableFlags>(flags), ImVec2(outer_w, outer_h), inner_width) ? 1
                                                                                                                                                  : 0;
}

void UiEndTable(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndTable();
    }
}

void UiTableNextRow(void* /*user*/, int32_t flags, float min_row_height)
{
    if (Context() != nullptr)
    {
        ImGui::TableNextRow(static_cast<ImGuiTableRowFlags>(flags), min_row_height);
    }
}

int32_t UiTableNextColumn(void* /*user*/)
{
    return Context() != nullptr && ImGui::TableNextColumn() ? 1 : 0;
}

int32_t UiCollapsingHeader(void* /*user*/, const char* label, int32_t flags)
{
    return Context() != nullptr && ImGui::CollapsingHeader(label, static_cast<ImGuiTreeNodeFlags>(flags)) ? 1 : 0;
}

void UiSetNextItemOpen(void* /*user*/, int32_t is_open, int32_t cond)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextItemOpen(is_open != 0, static_cast<ImGuiCond>(cond));
    }
}

int32_t UiSelectable(void* /*user*/, const char* label, int32_t selected, int32_t flags, float width, float height)
{
    return Context() != nullptr && ImGui::Selectable(label, selected != 0, static_cast<ImGuiSelectableFlags>(flags), ImVec2(width, height)) ? 1 : 0;
}

int32_t UiSmallButton(void* /*user*/, const char* label)
{
    return Context() != nullptr && ImGui::SmallButton(label) ? 1 : 0;
}

int32_t UiArrowButton(void* /*user*/, const char* str_id, int32_t dir)
{
    return Context() != nullptr && ImGui::ArrowButton(str_id, static_cast<ImGuiDir>(dir)) ? 1 : 0;
}

void UiBullet(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::Bullet();
    }
}

void UiNewLine(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::NewLine();
    }
}

void UiBeginGroup(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::BeginGroup();
    }
}

void UiEndGroup(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndGroup();
    }
}

void UiIndent(void* /*user*/, float width)
{
    if (Context() != nullptr)
    {
        ImGui::Indent(width);
    }
}

void UiUnindent(void* /*user*/, float width)
{
    if (Context() != nullptr)
    {
        ImGui::Unindent(width);
    }
}

void UiAlignTextToFramePadding(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::AlignTextToFramePadding();
    }
}

void UiSetCursorPos(void* /*user*/, float x, float y)
{
    if (Context() != nullptr)
    {
        ImGui::SetCursorPos(ImVec2(x, y));
    }
}

void UiSetCursorPosY(void* /*user*/, float y)
{
    if (Context() != nullptr)
    {
        ImGui::SetCursorPosY(y);
    }
}

void UiSetTooltip(void* /*user*/, const char* text)
{
    if (Context() != nullptr)
    {
        ImGui::SetTooltip("%s", text != nullptr ? text : "");
    }
}

void UiTextDisabled(void* /*user*/, const char* text)
{
    if (Context() != nullptr)
    {
        ImGui::TextDisabled("%s", text != nullptr ? text : "");
    }
}

void UiTextWrapped(void* /*user*/, const char* text)
{
    if (Context() != nullptr)
    {
        ImGui::TextWrapped("%s", text != nullptr ? text : "");
    }
}

int32_t UiTextLink(void* /*user*/, const char* label)
{
    return Context() != nullptr && ImGui::TextLink(label) ? 1 : 0;
}

int32_t UiInputTextWithHint(void* /*user*/, const char* label, const char* hint, const char* initial_text, int32_t flags)
{
    if (Context() == nullptr || label == nullptr)
    {
        return 0;
    }
    const ImGuiID id = ImGui::GetID(label);
    std::vector<char>& buffer = g_input_texts[id];
    const char* initial = initial_text != nullptr ? initial_text : "";
    const size_t initial_length = std::strlen(initial);
    const size_t wanted = initial_length + 256u;
    if (buffer.empty() || buffer.size() < wanted)
    {
        buffer.resize(wanted, 0);
    }
    if (ImGui::GetActiveID() != id)
    {
        std::memset(buffer.data(), 0, buffer.size());
        std::memcpy(buffer.data(), initial, initial_length);
    }
    ImGuiInputTextFlags clean_flags = static_cast<ImGuiInputTextFlags>(flags);
    clean_flags &= ~(ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory |
                     ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_CallbackCharFilter | ImGuiInputTextFlags_CallbackEdit);
    const bool changed = ImGui::InputTextWithHint(label, hint != nullptr ? hint : "", buffer.data(), buffer.size(), clean_flags, nullptr, nullptr);
    g_last_input_text = id;
    return changed ? 1 : 0;
}

std::vector<ImVec2> PointsFromXy(const float* xy, int32_t count)
{
    std::vector<ImVec2> points;
    if (xy != nullptr && count > 0)
    {
        points.resize(static_cast<size_t>(count));
        for (int32_t i = 0; i < count; i++)
        {
            points[static_cast<size_t>(i)] = ImVec2(xy[i * 2], xy[i * 2 + 1]);
        }
    }
    return points;
}

void UiDrawConvexPolyFilled(void* /*user*/, const float* xy, int32_t count, uint32_t col, int32_t flags)
{
    ImDrawList* draw = CurrentDrawList();
    if (draw == nullptr)
    {
        return;
    }
    const std::vector<ImVec2> points = PointsFromXy(xy, count);
    if (!points.empty())
    {
        draw->AddConvexPolyFilled(points.data(), count, col, static_cast<ImDrawFlags>(flags));
    }
}

void UiDrawConcavePolyFilled(void* /*user*/, const float* xy, int32_t count, uint32_t col)
{
    ImDrawList* draw = CurrentDrawList();
    if (draw == nullptr)
    {
        return;
    }
    const std::vector<ImVec2> points = PointsFromXy(xy, count);
    if (!points.empty())
    {
        draw->AddConcavePolyFilled(points.data(), count, col);
    }
}

void UiDrawEllipse(void* /*user*/, float cx, float cy, float rx, float ry, uint32_t col, float rot, int32_t segments, float thickness, int32_t flags)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddEllipse(ImVec2(cx, cy), ImVec2(rx, ry), col, rot, segments, thickness, static_cast<ImDrawFlags>(flags));
    }
}

void UiDrawEllipseFilled(void* /*user*/, float cx, float cy, float rx, float ry, uint32_t col, float rot, int32_t segments)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddEllipseFilled(ImVec2(cx, cy), ImVec2(rx, ry), col, rot, segments);
    }
}

void UiDrawTriangleFilled(void* /*user*/, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t col)
{
    if (ImDrawList* draw = CurrentDrawList())
    {
        draw->AddTriangleFilled(ImVec2(x1, y1), ImVec2(x2, y2), ImVec2(x3, y3), col);
    }
}

void UiDrawTextFont(void* /*user*/,
                    uint64_t font_id,
                    float size,
                    float x,
                    float y,
                    uint32_t col,
                    const char* text,
                    int32_t text_length,
                    float wrap_width,
                    const float* clip_rect)
{
    ImDrawList* draw = CurrentDrawList();
    if (draw == nullptr)
    {
        return;
    }
    ImFont* font = HostFontFromId(font_id);
    const char* begin = text != nullptr ? text : "";
    const char* end = text_length >= 0 ? begin + text_length : nullptr;
    ImVec4 clip;
    const ImVec4* clip_ptr = nullptr;
    if (clip_rect != nullptr)
    {
        clip = ImVec4(clip_rect[0], clip_rect[1], clip_rect[2], clip_rect[3]);
        clip_ptr = &clip;
    }
    draw->AddText(font, size, ImVec2(x, y), col, begin, end, wrap_width, clip_ptr);
}

/* ------------------------------------------------------------------ UI tunnel version 5 */

void UiPushIdStr(void* /*user*/, const char* str)
{
    if (Context() != nullptr)
    {
        ImGui::PushID(str != nullptr ? str : "");
    }
}

distimgui_float_result
UiSliderFloat(void* /*user*/, const char* label, float value, float min_value, float max_value, const char* format, int32_t flags)
{
    distimgui_float_result result = {value, 0};
    if (Context() != nullptr)
    {
        float current = value;
        result.changed =
            ImGui::SliderFloat(label, &current, min_value, max_value, format != nullptr ? format : "%.3f", static_cast<ImGuiSliderFlags>(flags)) ? 1
                                                                                                                                                 : 0;
        result.value = current;
    }
    return result;
}

distimgui_int_result
UiSliderInt(void* /*user*/, const char* label, int32_t value, int32_t min_value, int32_t max_value, const char* format, int32_t flags)
{
    distimgui_int_result result = {value, 0};
    if (Context() != nullptr)
    {
        int current = value;
        result.changed =
            ImGui::SliderInt(label, &current, min_value, max_value, format != nullptr ? format : "%d", static_cast<ImGuiSliderFlags>(flags)) ? 1 : 0;
        result.value = current;
    }
    return result;
}

distimgui_float4_result UiSliderFloatN(void* /*user*/,
                                       const char* label,
                                       int32_t components,
                                       float v0,
                                       float v1,
                                       float v2,
                                       float v3,
                                       float min_value,
                                       float max_value,
                                       const char* format,
                                       int32_t flags)
{
    distimgui_float4_result result = {{v0, v1, v2, v3}, 0};
    if (Context() == nullptr || components < 1 || components > 4)
    {
        return result;
    }
    float values[4] = {v0, v1, v2, v3};
    result.changed = ImGui::SliderScalarN(label,
                                          ImGuiDataType_Float,
                                          values,
                                          components,
                                          &min_value,
                                          &max_value,
                                          format != nullptr ? format : "%.3f",
                                          static_cast<ImGuiSliderFlags>(flags))
                       ? 1
                       : 0;
    for (int i = 0; i < 4; i++)
    {
        result.value[i] = values[i];
    }
    return result;
}

distimgui_float4_result UiInputFloatN(void* /*user*/,
                                      const char* label,
                                      int32_t components,
                                      float v0,
                                      float v1,
                                      float v2,
                                      float v3,
                                      float step,
                                      float step_fast,
                                      const char* format,
                                      int32_t flags)
{
    distimgui_float4_result result = {{v0, v1, v2, v3}, 0};
    if (Context() == nullptr || components < 1 || components > 4)
    {
        return result;
    }
    float values[4] = {v0, v1, v2, v3};
    result.changed = ImGui::InputScalarN(label,
                                         ImGuiDataType_Float,
                                         values,
                                         components,
                                         &step,
                                         &step_fast,
                                         format != nullptr ? format : "%.3f",
                                         static_cast<ImGuiInputTextFlags>(flags))
                       ? 1
                       : 0;
    for (int i = 0; i < 4; i++)
    {
        result.value[i] = values[i];
    }
    return result;
}

void UiProgressBar(void* /*user*/, float fraction, float width, float height, const char* overlay)
{
    if (Context() != nullptr)
    {
        ImGui::ProgressBar(fraction, ImVec2(width, height), overlay != nullptr && overlay[0] != '\0' ? overlay : nullptr);
    }
}

int32_t UiRadioButton(void* /*user*/, const char* label, int32_t active)
{
    return Context() != nullptr && ImGui::RadioButton(label, active != 0) ? 1 : 0;
}

int32_t UiTreeNodeEx(void* /*user*/, const char* label, int32_t flags)
{
    return Context() != nullptr && ImGui::TreeNodeEx(label, static_cast<ImGuiTreeNodeFlags>(flags)) ? 1 : 0;
}

void UiTreePop(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::TreePop();
    }
}

int32_t UiBeginMainMenuBar(void* /*user*/)
{
    return Context() != nullptr && ImGui::BeginMainMenuBar() ? 1 : 0;
}

void UiEndMainMenuBar(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndMainMenuBar();
    }
}

int32_t UiBeginMenuBar(void* /*user*/)
{
    return Context() != nullptr && ImGui::BeginMenuBar() ? 1 : 0;
}

void UiEndMenuBar(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndMenuBar();
    }
}

void UiSeparatorText(void* /*user*/, const char* label)
{
    if (Context() != nullptr)
    {
        ImGui::SeparatorText(label != nullptr ? label : "");
    }
}

void UiPushStyleVarFloat(void* /*user*/, int32_t idx, float val)
{
    if (Context() != nullptr)
    {
        ImGui::PushStyleVar(static_cast<ImGuiStyleVar>(idx), val);
    }
}

void UiPushStyleVarX(void* /*user*/, int32_t idx, float val_x)
{
    if (Context() != nullptr)
    {
        ImGui::PushStyleVarX(static_cast<ImGuiStyleVar>(idx), val_x);
    }
}

void UiPushStyleVarY(void* /*user*/, int32_t idx, float val_y)
{
    if (Context() != nullptr)
    {
        ImGui::PushStyleVarY(static_cast<ImGuiStyleVar>(idx), val_y);
    }
}

int32_t UiInputTextMultiline(void* /*user*/, const char* label, const char* initial_text, float width, float height, int32_t flags)
{
    if (Context() == nullptr || label == nullptr)
    {
        return 0;
    }
    const ImGuiID id = ImGui::GetID(label);
    std::vector<char>& buffer = g_input_texts[id];
    const char* initial = initial_text != nullptr ? initial_text : "";
    const size_t initial_length = std::strlen(initial);
    const size_t wanted = initial_length + 1024u;
    if (buffer.empty() || buffer.size() < wanted)
    {
        buffer.resize(wanted, 0);
    }
    if (ImGui::GetActiveID() != id)
    {
        std::memset(buffer.data(), 0, buffer.size());
        std::memcpy(buffer.data(), initial, initial_length);
    }
    ImGuiInputTextFlags clean_flags = static_cast<ImGuiInputTextFlags>(flags);
    clean_flags &= ~(ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory |
                     ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_CallbackCharFilter | ImGuiInputTextFlags_CallbackEdit);
    const bool changed = ImGui::InputTextMultiline(label, buffer.data(), buffer.size(), ImVec2(width, height), clean_flags);
    g_last_input_text = id;
    return changed ? 1 : 0;
}

distimgui_color_rgba UiColorEdit4(void* /*user*/, const char* label, distimgui_color_rgba col, int32_t flags)
{
    float values[4] = {col.r, col.g, col.b, col.a};
    if (Context() != nullptr)
    {
        ImGui::ColorEdit4(label, values, static_cast<ImGuiColorEditFlags>(flags));
    }
    distimgui_color_rgba result = {values[0], values[1], values[2], values[3]};
    return result;
}

distimgui_color_rgba UiColorEdit3(void* /*user*/, const char* label, distimgui_color_rgba col, int32_t flags)
{
    float values[3] = {col.r, col.g, col.b};
    if (Context() != nullptr)
    {
        ImGui::ColorEdit3(label, values, static_cast<ImGuiColorEditFlags>(flags));
    }
    distimgui_color_rgba result = {values[0], values[1], values[2], col.a};
    return result;
}

int32_t UiBeginListBox(void* /*user*/, const char* label, float width, float height)
{
    return Context() != nullptr && ImGui::BeginListBox(label, ImVec2(width, height)) ? 1 : 0;
}

void UiEndListBox(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::EndListBox();
    }
}

void UiTableSetupColumn(void* /*user*/, const char* label, int32_t flags, float init_width_or_weight, uint32_t user_id)
{
    if (Context() != nullptr)
    {
        ImGui::TableSetupColumn(label, static_cast<ImGuiTableColumnFlags>(flags), init_width_or_weight, static_cast<ImGuiID>(user_id));
    }
}

void UiTableHeadersRow(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::TableHeadersRow();
    }
}

void UiTableHeader(void* /*user*/, const char* label)
{
    if (Context() != nullptr)
    {
        ImGui::TableHeader(label);
    }
}

int32_t UiTableGetColumnCount(void* /*user*/)
{
    return Context() != nullptr ? ImGui::TableGetColumnCount() : 0;
}

int32_t UiTableGetColumnIndex(void* /*user*/)
{
    return Context() != nullptr ? ImGui::TableGetColumnIndex() : 0;
}

int32_t UiTableGetRowIndex(void* /*user*/)
{
    return Context() != nullptr ? ImGui::TableGetRowIndex() : 0;
}

int32_t UiTableGetColumnFlags(void* /*user*/, int32_t column_n)
{
    return Context() != nullptr ? static_cast<int32_t>(ImGui::TableGetColumnFlags(column_n)) : 0;
}

void UiTableSetColumnEnabled(void* /*user*/, int32_t column_n, int32_t v)
{
    if (Context() != nullptr)
    {
        ImGui::TableSetColumnEnabled(column_n, v != 0);
    }
}

void UiTableSetupScrollFreeze(void* /*user*/, int32_t cols, int32_t rows)
{
    if (Context() != nullptr)
    {
        ImGui::TableSetupScrollFreeze(cols, rows);
    }
}

void UiTableSetBgColor(void* /*user*/, int32_t target, uint32_t color, int32_t column_n)
{
    if (Context() != nullptr)
    {
        ImGui::TableSetBgColor(static_cast<ImGuiTableBgTarget>(target), static_cast<ImU32>(color), column_n);
    }
}

void UiTableAngledHeadersRow(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::TableAngledHeadersRow();
    }
}

void UiSetNextItemAllowOverlap(void* /*user*/)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextItemAllowOverlap();
    }
}

void UiSetNextWindowCollapsed(void* /*user*/, int32_t collapsed, int32_t cond)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextWindowCollapsed(collapsed != 0, static_cast<ImGuiCond>(cond));
    }
}

int32_t UiTableSetColumnIndex(void* /*user*/, int32_t column_n)
{
    return Context() != nullptr && ImGui::TableSetColumnIndex(column_n) ? 1 : 0;
}

const char* UiTableGetColumnName(void* /*user*/, int32_t column_n)
{
    return Context() != nullptr ? ImGui::TableGetColumnName(column_n) : "";
}

void UiPushItemWidth(void* /*user*/, float item_width)
{
    if (Context() != nullptr)
        ImGui::PushItemWidth(item_width);
}

void UiPopItemWidth(void* /*user*/)
{
    if (Context() != nullptr)
        ImGui::PopItemWidth();
}

float UiCalcItemWidth(void* /*user*/)
{
    return Context() != nullptr ? ImGui::CalcItemWidth() : 0.0f;
}

void UiPushTextWrapPos(void* /*user*/, float wrap_local_pos_x)
{
    if (Context() != nullptr)
        ImGui::PushTextWrapPos(wrap_local_pos_x);
}

void UiPopTextWrapPos(void* /*user*/)
{
    if (Context() != nullptr)
        ImGui::PopTextWrapPos();
}

void UiSetScrollFromPosX(void* /*user*/, float local_x, float center_x_ratio)
{
    if (Context() != nullptr)
        ImGui::SetScrollFromPosX(local_x, center_x_ratio);
}

void UiSetScrollFromPosY(void* /*user*/, float local_y, float center_y_ratio)
{
    if (Context() != nullptr)
        ImGui::SetScrollFromPosY(local_y, center_y_ratio);
}

void UiSetNextWindowScroll(void* /*user*/, float scroll_x, float scroll_y)
{
    if (Context() != nullptr)
        ImGui::SetNextWindowScroll(ImVec2(scroll_x, scroll_y));
}

int32_t UiIsItemEdited(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsItemEdited() ? 1 : 0;
}

int32_t UiIsItemActivated(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsItemActivated() ? 1 : 0;
}

int32_t UiIsItemDeactivatedAfterEdit(void* /*user*/)
{
    return Context() != nullptr && ImGui::IsItemDeactivatedAfterEdit() ? 1 : 0;
}

int32_t UiGetKeyPressedAmount(void* /*user*/, int32_t key, float repeat_delay, float repeat_rate)
{
    return Context() != nullptr ? ImGui::GetKeyPressedAmount(static_cast<ImGuiKey>(key), repeat_delay, repeat_rate) : 0;
}

const char* UiGetStyleColorName(void* /*user*/, int32_t idx)
{
    return Context() != nullptr ? ImGui::GetStyleColorName(static_cast<ImGuiCol>(idx)) : "";
}

void UiPlotLines(void* /*user*/,
                 const char* label,
                 const float* values,
                 int32_t values_count,
                 int32_t values_offset,
                 const char* overlay_text,
                 float scale_min,
                 float scale_max,
                 float graph_size_x,
                 float graph_size_y)
{
    if (Context() != nullptr && values != nullptr && values_count > 0)
    {
        ImGui::PlotLines(label, values, values_count, values_offset, overlay_text, scale_min, scale_max, ImVec2(graph_size_x, graph_size_y));
    }
}

void UiPlotHistogram(void* /*user*/,
                     const char* label,
                     const float* values,
                     int32_t values_count,
                     int32_t values_offset,
                     const char* overlay_text,
                     float scale_min,
                     float scale_max,
                     float graph_size_x,
                     float graph_size_y)
{
    if (Context() != nullptr && values != nullptr && values_count > 0)
    {
        ImGui::PlotHistogram(label, values, values_count, values_offset, overlay_text, scale_min, scale_max, ImVec2(graph_size_x, graph_size_y));
    }
}

/* ------------------------------------------------------------------ UI tunnel version 6 */

uint32_t UiGetActiveId(void* /*user*/)
{
    return Context() != nullptr ? static_cast<uint32_t>(GImGui->ActiveId) : 0u;
}

int32_t UiIsKeyReleased(void* /*user*/, int32_t key)
{
    return Context() != nullptr && ImGui::IsKeyReleased(static_cast<ImGuiKey>(key)) ? 1 : 0;
}

void UiPushIdPtr(void* /*user*/, uint64_t ptr)
{
    if (Context() != nullptr)
    {
        ImGui::PushID(reinterpret_cast<const void*>(static_cast<uintptr_t>(ptr)));
    }
}

void UiSetWindowPos(void* /*user*/, float x, float y, int32_t cond)
{
    if (Context() != nullptr)
    {
        ImGui::SetWindowPos(ImVec2(x, y), static_cast<ImGuiCond>(cond));
    }
}

void UiSetNextWindowSizeConstraints(void* /*user*/, float min_x, float min_y, float max_x, float max_y)
{
    if (Context() != nullptr)
    {
        ImGui::SetNextWindowSizeConstraints(ImVec2(min_x, min_y), ImVec2(max_x, max_y));
    }
}

void UiSetNextWindowClass(void* /*user*/,
                          uint32_t viewport_flags_override_set,
                          uint32_t viewport_flags_override_clear,
                          uint32_t class_id,
                          uint32_t parent_viewport_id,
                          uint32_t parent_window_id)
{
    if (Context() == nullptr)
    {
        return;
    }
    ImGuiWindowClass window_class;
    window_class.ClassId = static_cast<ImGuiID>(class_id);
    window_class.ParentViewportId = static_cast<ImGuiID>(parent_viewport_id);
    window_class.FocusRouteParentWindowId = static_cast<ImGuiID>(parent_window_id);
    window_class.ViewportFlagsOverrideSet = static_cast<ImGuiViewportFlags>(viewport_flags_override_set);
    window_class.ViewportFlagsOverrideClear = static_cast<ImGuiViewportFlags>(viewport_flags_override_clear);
    ImGui::SetNextWindowClass(&window_class);
}

void UiSeparatorEx(void* /*user*/, int32_t flags, float thickness)
{
    if (Context() != nullptr)
    {
        ImGui::SeparatorEx(static_cast<ImGuiSeparatorFlags>(flags), thickness);
    }
}

distimgui_vec2_result UiCalcItemSize(void* /*user*/, float size_x, float size_y, float default_w, float default_h)
{
    distimgui_vec2_result result = {size_x, size_y};
    if (Context() != nullptr)
    {
        const ImVec2 size = ImGui::CalcItemSize(ImVec2(size_x, size_y), default_w, default_h);
        result.x = size.x;
        result.y = size.y;
    }
    return result;
}

int32_t
UiBeginTableEx(void* /*user*/, const char* str_id, uint32_t id, int32_t columns, int32_t flags, float outer_w, float outer_h, float inner_width)
{
    return Context() != nullptr &&
                   ImGui::BeginTableEx(
                       str_id, static_cast<ImGuiID>(id), columns, static_cast<ImGuiTableFlags>(flags), ImVec2(outer_w, outer_h), inner_width)
             ? 1
             : 0;
}

void UiTableGetSortSpecs(void* /*user*/, distimgui_table_sort_specs* out)
{
    if (out == nullptr)
    {
        return;
    }
    std::memset(out, 0, sizeof(*out));
    if (Context() == nullptr)
    {
        return;
    }
    const ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs();
    if (specs == nullptr)
    {
        return;
    }
    out->specs_count = specs->SpecsCount;
    out->specs_dirty = specs->SpecsDirty ? 1 : 0;
    if (specs->Specs != nullptr && specs->SpecsCount > 0)
    {
        const int count = specs->SpecsCount < 8 ? specs->SpecsCount : 8;
        for (int i = 0; i < count; i++)
        {
            out->specs[i].column_user_id = static_cast<uint32_t>(specs->Specs[i].ColumnUserID);
            out->specs[i].column_index = specs->Specs[i].ColumnIndex;
            out->specs[i].sort_order = specs->Specs[i].SortOrder;
            out->specs[i].sort_direction = static_cast<int32_t>(specs->Specs[i].SortDirection);
        }
    }
}

void UiTableSetSortSpecsDirty(void* /*user*/, int32_t dirty)
{
    if (Context() == nullptr)
    {
        return;
    }
    ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs();
    if (specs != nullptr)
    {
        specs->SpecsDirty = dirty != 0;
    }
}

int32_t UiTableGetHoveredColumn(void* /*user*/)
{
    return Context() != nullptr ? ImGui::TableGetHoveredColumn() : -1;
}

int32_t UiTableGetHoveredRow(void* /*user*/)
{
    return Context() != nullptr ? ImGui::TableGetHoveredRow() : -1;
}

int32_t UiSplitterBehavior(void* /*user*/,
                           float x0,
                           float y0,
                           float x1,
                           float y1,
                           uint32_t id,
                           int32_t axis,
                           float* size1,
                           float* size2,
                           float min_size1,
                           float min_size2,
                           float hover_extend,
                           float hover_visibility_delay,
                           uint32_t bg_col)
{
    if (Context() == nullptr || size1 == nullptr || size2 == nullptr)
    {
        return 0;
    }
    return ImGui::SplitterBehavior(ImRect(ImVec2(x0, y0), ImVec2(x1, y1)),
                                   static_cast<ImGuiID>(id),
                                   static_cast<ImGuiAxis>(axis),
                                   size1,
                                   size2,
                                   min_size1,
                                   min_size2,
                                   hover_extend,
                                   hover_visibility_delay,
                                   bg_col)
             ? 1
             : 0;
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
    &UiInputTextResult,
    &UiInputTextClear,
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
    &UiFontAddFromMemory,
    &UiPushFontId,
    &UiGetStyle,
    &UiDrawPolyline,
    &UiDrawChannelsSplit,
    &UiDrawChannelsSetCurrent,
    &UiDrawChannelsMerge,
    &UiCheckbox,
    &UiInputFloat,
    &UiInputInt,
    &UiDragInt,
    &UiDragFloatN,
    &UiGetStyleColorVec4,
    &UiGetFontBakedAscent,
    &UiGetFontAtlasTexture,
    &UiFontCalcTextSize,
    &UiFontCalcWordWrapPosition,
    &UiStateGetInt,
    &UiStateSetInt,
    &UiStateGetBool,
    &UiStateSetBool,
    &UiStateGetFloat,
    &UiStateSetFloat,
    &UiGetCursorPos,
    &UiGetCursorPosX,
    &UiGetCursorPosY,
    &UiGetItemRectMin,
    &UiGetItemRectMax,
    &UiGetItemRectSize,
    &UiGetItemID,
    &UiGetFrameCount,
    &UiGetMouseClickedCount,
    &UiIsAnyItemHovered,
    &UiIsItemActive,
    &UiIsMousePosValid,
    &UiIsRectVisible,
    &UiIsMouseDragPastThreshold,
    &UiIsKeyChordPressedEx,
    &UiGetTextLineHeight,
    &UiGetWindowHeight,
    &UiButtonBehavior,
    &UiItemAdd,
    &UiSetActiveID,
    &UiClearActiveID,
    &UiKeepAliveID,
    &UiFocusCurrentWindow,
    &UiErrorLog,
    &UiRenderArrow,
    &UiBeginCombo,
    &UiEndCombo,
    &UiBeginTabBar,
    &UiEndTabBar,
    &UiBeginTabItem,
    &UiEndTabItem,
    &UiTabItemButton,
    &UiBeginTable,
    &UiEndTable,
    &UiTableNextRow,
    &UiTableNextColumn,
    &UiCollapsingHeader,
    &UiSetNextItemOpen,
    &UiSelectable,
    &UiSmallButton,
    &UiArrowButton,
    &UiBullet,
    &UiNewLine,
    &UiBeginGroup,
    &UiEndGroup,
    &UiIndent,
    &UiUnindent,
    &UiAlignTextToFramePadding,
    &UiSetCursorPos,
    &UiSetCursorPosY,
    &UiSetTooltip,
    &UiTextDisabled,
    &UiTextWrapped,
    &UiTextLink,
    &UiInputTextWithHint,
    &UiDrawConvexPolyFilled,
    &UiDrawConcavePolyFilled,
    &UiDrawEllipse,
    &UiDrawEllipseFilled,
    &UiDrawTriangleFilled,
    &UiDrawTextFont,
    &UiPushIdStr,
    &UiSliderFloat,
    &UiSliderInt,
    &UiSliderFloatN,
    &UiInputFloatN,
    &UiProgressBar,
    &UiRadioButton,
    &UiTreeNodeEx,
    &UiTreePop,
    &UiBeginMainMenuBar,
    &UiEndMainMenuBar,
    &UiBeginMenuBar,
    &UiEndMenuBar,
    &UiSeparatorText,
    &UiPushStyleVarFloat,
    &UiPushStyleVarX,
    &UiPushStyleVarY,
    &UiInputTextMultiline,
    &UiColorEdit4,
    &UiColorEdit3,
    &UiBeginListBox,
    &UiEndListBox,
    &UiTableSetupColumn,
    &UiTableHeadersRow,
    &UiTableHeader,
    &UiTableGetColumnCount,
    &UiTableGetColumnIndex,
    &UiTableGetRowIndex,
    &UiTableGetColumnFlags,
    &UiTableSetColumnEnabled,
    &UiTableSetupScrollFreeze,
    &UiTableSetBgColor,
    &UiTableAngledHeadersRow,
    &UiSetNextItemAllowOverlap,
    &UiSetNextWindowCollapsed,
    &UiTableSetColumnIndex,
    &UiTableGetColumnName,
    &UiPushItemWidth,
    &UiPopItemWidth,
    &UiCalcItemWidth,
    &UiPushTextWrapPos,
    &UiPopTextWrapPos,
    &UiSetScrollFromPosX,
    &UiSetScrollFromPosY,
    &UiSetNextWindowScroll,
    &UiIsItemEdited,
    &UiIsItemActivated,
    &UiIsItemDeactivatedAfterEdit,
    &UiGetKeyPressedAmount,
    &UiGetStyleColorName,
    &UiPlotLines,
    &UiPlotHistogram,
    &UiGetActiveId,
    &UiIsKeyReleased,
    &UiPushIdPtr,
    &UiSetWindowPos,
    &UiSetNextWindowSizeConstraints,
    &UiSetNextWindowClass,
    &UiSeparatorEx,
    &UiCalcItemSize,
    &UiBeginTableEx,
    &UiTableGetSortSpecs,
    &UiTableSetSortSpecsDirty,
    &UiTableGetHoveredColumn,
    &UiTableGetHoveredRow,
    &UiSplitterBehavior,
    &UiFontAddFromMemoryGlyphs,
};
}  // namespace

extern "C" const distimgui_ui_tunnel* distimgui_host_ui_tunnel(void)
{
    return &g_ui_tunnel;
}
