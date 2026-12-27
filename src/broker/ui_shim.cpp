// Broker-side UI tunnel: every call is forwarded to the host process through the shared-memory
// request/reply channel (DISTIMGUI_BROKER_MSG_UI_CALL / UI_REPLY). Generated from the UI tunnel
// signature list; keep in sync with include/host/distimgui_ui_tunnel.h when the tunnel changes.

#include "host/distimgui_broker_protocol.h"
#include "host/distimgui_broker_ui_ops.h"
#include "host/distimgui_host.h"
#include "host/distimgui_ui_tunnel.h"

#include <cstdio>
#include <cstring>

extern "C" int32_t distimgui_broker_ui_call(const distimgui_broker_ui_request* request,
                                            const void* data,
                                            uint32_t data_size,
                                            distimgui_broker_ui_reply* reply,
                                            void* out_data,
                                            uint32_t out_capacity);

namespace
{
distimgui_broker_ui_request g_request;
distimgui_broker_ui_reply g_reply;

void Reset(uint32_t op)
{
    std::memset(&g_request, 0, sizeof(g_request));
    std::memset(&g_reply, 0, sizeof(g_reply));
    g_request.op = op;
}

bool Call(const void* data = nullptr, uint32_t data_size = 0, void* out_data = nullptr, uint32_t out_capacity = 0)
{
    return distimgui_broker_ui_call(&g_request, data, data_size, &g_reply, out_data, out_capacity) != 0;
}

void SetText(char* destination, size_t capacity, const char* source)
{
    if (source != nullptr)
    {
        std::snprintf(destination, capacity, "%s", source);
    }
    else if (capacity > 0)
    {
        destination[0] = '\0';
    }
}

void Ui_get_frame_state(void* /*user*/, distimgui_ui_frame_state* out)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_frame_state);
    Call(nullptr, 0, out, sizeof(distimgui_ui_frame_state));
}

void Ui_set_want_capture_mouse(void* /*user*/, int32_t want)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_want_capture_mouse);
    g_request.i[0] = want;
    Call();
}

int32_t Ui_begin_child(void* /*user*/, const char* title, float width, float height, int32_t child_flags, int32_t window_flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_child);
    SetText(g_request.text, sizeof(g_request.text), title);
    g_request.f[0] = width;
    g_request.f[1] = height;
    g_request.i[0] = child_flags;
    g_request.i[1] = window_flags;
    Call();
    return g_reply.i[0];
}

void Ui_end_child(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_child);
    Call();
}

void Ui_begin_disabled(void* /*user*/, int32_t disabled)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_disabled);
    g_request.i[0] = disabled;
    Call();
}

void Ui_end_disabled(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_disabled);
    Call();
}

int32_t Ui_begin_popup(void* /*user*/, const char* id, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_popup);
    SetText(g_request.text, sizeof(g_request.text), id);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

void Ui_end_popup(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_popup);
    Call();
}

int32_t Ui_begin_tooltip(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_tooltip);
    Call();
    return g_reply.i[0];
}

void Ui_end_tooltip(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_tooltip);
    Call();
}

void Ui_close_current_popup(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_close_current_popup);
    Call();
}

void Ui_open_popup(void* /*user*/, const char* id, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_open_popup);
    SetText(g_request.text, sizeof(g_request.text), id);
    g_request.i[0] = flags;
    Call();
}

int32_t Ui_is_popup_open(void* /*user*/, const char* id, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_popup_open);
    SetText(g_request.text, sizeof(g_request.text), id);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

int32_t Ui_button(void* /*user*/, const char* label, float width, float height)
{
    Reset(DISTIMGUI_BROKER_UI_OP_button);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.f[0] = width;
    g_request.f[1] = height;
    Call();
    return g_reply.i[0];
}

int32_t Ui_invisible_button(void* /*user*/, const char* label, float width, float height, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_invisible_button);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.f[0] = width;
    g_request.f[1] = height;
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

int32_t Ui_input_text(void* /*user*/, const char* label, const char* initial_text, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_input_text);
    SetText(g_request.text, sizeof(g_request.text), label);
    SetText(g_request.text2, sizeof(g_request.text2), initial_text);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

const char* Ui_input_text_result(void* /*user*/, uint32_t* out_length)
{
    Reset(DISTIMGUI_BROKER_UI_OP_input_text_result);
    Call();
    if (out_length != nullptr)
    {
        *out_length = g_reply.text_length;
    }
    return g_reply.text;
}

void Ui_input_text_clear(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_input_text_clear);
    Call();
}

void Ui_text_unformatted(void* /*user*/, const char* text, const char* text_end)
{
    Reset(DISTIMGUI_BROKER_UI_OP_text_unformatted);
    SetText(g_request.text, sizeof(g_request.text), text);
    g_request.i[0] = text_end != nullptr && text != nullptr ? static_cast<int32_t>(text_end - text) : -1;
    Call();
}

void Ui_same_line(void* /*user*/, float offset_from_start_x, float spacing)
{
    Reset(DISTIMGUI_BROKER_UI_OP_same_line);
    g_request.f[0] = offset_from_start_x;
    g_request.f[1] = spacing;
    Call();
}

void Ui_set_next_item_width(void* /*user*/, float width)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_next_item_width);
    g_request.f[0] = width;
    Call();
}

void Ui_set_next_window_content_size(void* /*user*/, float width, float height)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_next_window_content_size);
    g_request.f[0] = width;
    g_request.f[1] = height;
    Call();
}

void Ui_set_next_window_pos(void* /*user*/, float x, float y, int32_t cond, float pivot_x, float pivot_y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_next_window_pos);
    g_request.f[0] = x;
    g_request.f[1] = y;
    g_request.i[0] = cond;
    g_request.f[2] = pivot_x;
    g_request.f[3] = pivot_y;
    Call();
}

void Ui_set_next_window_size(void* /*user*/, float width, float height, int32_t cond)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_next_window_size);
    g_request.f[0] = width;
    g_request.f[1] = height;
    g_request.i[0] = cond;
    Call();
}

void Ui_set_next_window_focus(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_next_window_focus);
    Call();
}

void Ui_set_next_window_bg_alpha(void* /*user*/, float alpha)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_next_window_bg_alpha);
    g_request.f[0] = alpha;
    Call();
}

void Ui_set_scroll_here_y(void* /*user*/, float center_y_ratio)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_scroll_here_y);
    g_request.f[0] = center_y_ratio;
    Call();
}

void Ui_set_scroll_x(void* /*user*/, float value)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_scroll_x);
    g_request.f[0] = value;
    Call();
}

void Ui_set_scroll_y(void* /*user*/, float value)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_scroll_y);
    g_request.f[0] = value;
    Call();
}

void Ui_set_cursor_screen_pos(void* /*user*/, float x, float y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_cursor_screen_pos);
    g_request.f[0] = x;
    g_request.f[1] = y;
    Call();
}

void Ui_set_keyboard_focus_here(void* /*user*/, int32_t offset)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_keyboard_focus_here);
    g_request.i[0] = offset;
    Call();
}

void Ui_set_window_focus(void* /*user*/, const char* name)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_window_focus);
    SetText(g_request.text, sizeof(g_request.text), name);
    g_request.i[0] = name != nullptr ? 1 : 0;
    Call();
}

void Ui_set_mouse_cursor(void* /*user*/, int32_t cursor)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_mouse_cursor);
    g_request.i[0] = cursor;
    Call();
}

void Ui_set_next_frame_want_capture_keyboard(void* /*user*/, int32_t want)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_next_frame_want_capture_keyboard);
    g_request.i[0] = want;
    Call();
}

void Ui_bring_current_window_to_front(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_bring_current_window_to_front);
    Call();
}

void Ui_get_content_region_avail(void* /*user*/, float* width, float* height)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_content_region_avail);
    Call();
    if (width != nullptr)
    {
        *width = g_reply.f[0];
    }
    if (height != nullptr)
    {
        *height = g_reply.f[1];
    }
}

void Ui_get_cursor_screen_pos(void* /*user*/, float* x, float* y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_cursor_screen_pos);
    Call();
    if (x != nullptr)
    {
        *x = g_reply.f[0];
    }
    if (y != nullptr)
    {
        *y = g_reply.f[1];
    }
}

float Ui_get_scroll_x(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_scroll_x);
    Call();
    return g_reply.f[0];
}

float Ui_get_scroll_y(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_scroll_y);
    Call();
    return g_reply.f[0];
}

float Ui_get_scroll_max_y(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_scroll_max_y);
    Call();
    return g_reply.f[0];
}

void Ui_get_window_pos(void* /*user*/, float* x, float* y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_window_pos);
    Call();
    if (x != nullptr)
    {
        *x = g_reply.f[0];
    }
    if (y != nullptr)
    {
        *y = g_reply.f[1];
    }
}

void Ui_get_window_size(void* /*user*/, float* width, float* height)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_window_size);
    Call();
    if (width != nullptr)
    {
        *width = g_reply.f[0];
    }
    if (height != nullptr)
    {
        *height = g_reply.f[1];
    }
}

float Ui_get_window_width(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_window_width);
    Call();
    return g_reply.f[0];
}

float Ui_get_frame_height(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_frame_height);
    Call();
    return g_reply.f[0];
}

float Ui_get_frame_height_with_spacing(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_frame_height_with_spacing);
    Call();
    return g_reply.f[0];
}

float Ui_get_text_line_height_with_spacing(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_text_line_height_with_spacing);
    Call();
    return g_reply.f[0];
}

float Ui_get_font_size(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_font_size);
    Call();
    return g_reply.f[0];
}

double Ui_get_time(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_time);
    Call();
    return static_cast<double>(g_reply.f[0]);
}

void Ui_get_window_scrollbar_rect(void* /*user*/, int32_t axis, float* x0, float* y0, float* x1, float* y1)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_window_scrollbar_rect);
    g_request.i[0] = axis;
    Call();
    if (x0 != nullptr)
    {
        *x0 = g_reply.f[0];
    }
    if (y0 != nullptr)
    {
        *y0 = g_reply.f[1];
    }
    if (x1 != nullptr)
    {
        *x1 = g_reply.f[2];
    }
    if (y1 != nullptr)
    {
        *y1 = g_reply.f[3];
    }
}

void Ui_calc_text_size(
    void* /*user*/, const char* text, const char* text_end, int32_t hide_text_after_double_hash, float wrap_width, float* width, float* height)
{
    Reset(DISTIMGUI_BROKER_UI_OP_calc_text_size);
    SetText(g_request.text, sizeof(g_request.text), text);
    g_request.i[0] = text_end != nullptr && text != nullptr ? static_cast<int32_t>(text_end - text) : -1;
    g_request.i[1] = hide_text_after_double_hash;
    g_request.f[0] = wrap_width;
    Call();
    if (width != nullptr)
    {
        *width = g_reply.f[0];
    }
    if (height != nullptr)
    {
        *height = g_reply.f[1];
    }
}

uint32_t Ui_get_color_u32_idx(void* /*user*/, int32_t idx, float alpha_mul)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_color_u32_idx);
    g_request.i[0] = idx;
    g_request.f[0] = alpha_mul;
    Call();
    return g_reply.u[0];
}

uint32_t Ui_get_color_u32_col(void* /*user*/, uint32_t col, float alpha_mul)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_color_u32_col);
    g_request.u[0] = col;
    g_request.f[0] = alpha_mul;
    Call();
    return g_reply.u[0];
}

void Ui_push_style_color_vec4(void* /*user*/, int32_t idx, float r, float g, float b, float a)
{
    Reset(DISTIMGUI_BROKER_UI_OP_push_style_color_vec4);
    g_request.i[0] = idx;
    g_request.f[0] = r;
    g_request.f[1] = g;
    g_request.f[2] = b;
    g_request.f[3] = a;
    Call();
}

void Ui_push_style_color_u32(void* /*user*/, int32_t idx, uint32_t col)
{
    Reset(DISTIMGUI_BROKER_UI_OP_push_style_color_u32);
    g_request.i[0] = idx;
    g_request.u[0] = col;
    Call();
}

void Ui_pop_style_color(void* /*user*/, int32_t count)
{
    Reset(DISTIMGUI_BROKER_UI_OP_pop_style_color);
    g_request.i[0] = count;
    Call();
}

void Ui_push_style_var_vec2(void* /*user*/, int32_t idx, float x, float y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_push_style_var_vec2);
    g_request.i[0] = idx;
    g_request.f[0] = x;
    g_request.f[1] = y;
    Call();
}

void Ui_pop_style_var(void* /*user*/, int32_t count)
{
    Reset(DISTIMGUI_BROKER_UI_OP_pop_style_var);
    g_request.i[0] = count;
    Call();
}

void Ui_push_id(void* /*user*/, int32_t id)
{
    Reset(DISTIMGUI_BROKER_UI_OP_push_id);
    g_request.i[0] = id;
    Call();
}

void Ui_pop_id(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_pop_id);
    Call();
}

int32_t Ui_is_item_clicked(void* /*user*/, int32_t button)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_item_clicked);
    g_request.i[0] = button;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_item_deactivated(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_item_deactivated);
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_item_visible(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_item_visible);
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_window_appearing(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_window_appearing);
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_window_focused(void* /*user*/, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_window_focused);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_window_hovered(void* /*user*/, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_window_hovered);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_mouse_clicked(void* /*user*/, int32_t button, int32_t repeat)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_mouse_clicked);
    g_request.i[0] = button;
    g_request.i[1] = repeat;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_mouse_double_clicked(void* /*user*/, int32_t button)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_mouse_double_clicked);
    g_request.i[0] = button;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_mouse_down(void* /*user*/, int32_t button)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_mouse_down);
    g_request.i[0] = button;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_mouse_released(void* /*user*/, int32_t button)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_mouse_released);
    g_request.i[0] = button;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_mouse_dragging(void* /*user*/, int32_t button, float lock_threshold)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_mouse_dragging);
    g_request.i[0] = button;
    g_request.f[0] = lock_threshold;
    Call();
    return g_reply.i[0];
}

void Ui_get_mouse_drag_delta(void* /*user*/, int32_t button, float lock_threshold, float* dx, float* dy)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_mouse_drag_delta);
    g_request.i[0] = button;
    g_request.f[0] = lock_threshold;
    Call();
    if (dx != nullptr)
    {
        *dx = g_reply.f[0];
    }
    if (dy != nullptr)
    {
        *dy = g_reply.f[1];
    }
}

void Ui_reset_mouse_drag_delta(void* /*user*/, int32_t button)
{
    Reset(DISTIMGUI_BROKER_UI_OP_reset_mouse_drag_delta);
    g_request.i[0] = button;
    Call();
}

int32_t Ui_is_mouse_hovering_rect(void* /*user*/, float x0, float y0, float x1, float y1, int32_t clip)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_mouse_hovering_rect);
    g_request.f[0] = x0;
    g_request.f[1] = y0;
    g_request.f[2] = x1;
    g_request.f[3] = y1;
    g_request.i[0] = clip;
    Call();
    return g_reply.i[0];
}

void Ui_get_mouse_pos(void* /*user*/, float* x, float* y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_mouse_pos);
    Call();
    if (x != nullptr)
    {
        *x = g_reply.f[0];
    }
    if (y != nullptr)
    {
        *y = g_reply.f[1];
    }
}

int32_t Ui_is_key_down(void* /*user*/, int32_t key)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_key_down);
    g_request.i[0] = key;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_key_pressed(void* /*user*/, int32_t key, int32_t repeat)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_key_pressed);
    g_request.i[0] = key;
    g_request.i[1] = repeat;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_key_chord_pressed(void* /*user*/, int32_t key_chord)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_key_chord_pressed);
    g_request.i[0] = key_chord;
    Call();
    return g_reply.i[0];
}

int32_t Ui_shortcut(void* /*user*/, int32_t key_chord, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_shortcut);
    g_request.i[0] = key_chord;
    g_request.i[1] = flags;
    Call();
    return g_reply.i[0];
}

void Ui_draw_rect_filled(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float rounding, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_rect_filled);
    g_request.f[0] = x0;
    g_request.f[1] = y0;
    g_request.f[2] = x1;
    g_request.f[3] = y1;
    g_request.u[0] = col;
    g_request.f[4] = rounding;
    g_request.i[0] = flags;
    Call();
}

void Ui_draw_rect(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float rounding, float thickness, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_rect);
    g_request.f[0] = x0;
    g_request.f[1] = y0;
    g_request.f[2] = x1;
    g_request.f[3] = y1;
    g_request.u[0] = col;
    g_request.f[4] = rounding;
    g_request.f[5] = thickness;
    g_request.i[0] = flags;
    Call();
}

void Ui_draw_line(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float thickness, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_line);
    g_request.f[0] = x0;
    g_request.f[1] = y0;
    g_request.f[2] = x1;
    g_request.f[3] = y1;
    g_request.u[0] = col;
    g_request.f[4] = thickness;
    g_request.i[0] = flags;
    Call();
}

void Ui_draw_circle(void* /*user*/, float cx, float cy, float radius, uint32_t col, int32_t segments, float thickness)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_circle);
    g_request.f[0] = cx;
    g_request.f[1] = cy;
    g_request.f[2] = radius;
    g_request.u[0] = col;
    g_request.i[0] = segments;
    g_request.f[3] = thickness;
    Call();
}

void Ui_draw_circle_filled(void* /*user*/, float cx, float cy, float radius, uint32_t col, int32_t segments)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_circle_filled);
    g_request.f[0] = cx;
    g_request.f[1] = cy;
    g_request.f[2] = radius;
    g_request.u[0] = col;
    g_request.i[0] = segments;
    Call();
}

void Ui_draw_triangle(void* /*user*/, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t col, float thickness, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_triangle);
    g_request.f[0] = x1;
    g_request.f[1] = y1;
    g_request.f[2] = x2;
    g_request.f[3] = y2;
    g_request.f[4] = x3;
    g_request.f[5] = y3;
    g_request.u[0] = col;
    g_request.f[6] = thickness;
    g_request.i[0] = flags;
    Call();
}

void Ui_draw_text(void* /*user*/, float x, float y, uint32_t col, const char* text, const char* text_end)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_text);
    g_request.f[0] = x;
    g_request.f[1] = y;
    g_request.u[0] = col;
    SetText(g_request.text, sizeof(g_request.text), text);
    g_request.i[0] = text_end != nullptr && text != nullptr ? static_cast<int32_t>(text_end - text) : -1;
    Call();
}

void Ui_draw_glyph(void* /*user*/, float x, float y, float font_size, uint32_t col, uint32_t codepoint)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_glyph);
    g_request.f[0] = x;
    g_request.f[1] = y;
    g_request.f[2] = font_size;
    g_request.u[0] = col;
    g_request.u[1] = codepoint;
    Call();
}

void Ui_push_clip_rect(void* /*user*/, float x0, float y0, float x1, float y1, int32_t intersect_with_current)
{
    Reset(DISTIMGUI_BROKER_UI_OP_push_clip_rect);
    g_request.f[0] = x0;
    g_request.f[1] = y0;
    g_request.f[2] = x1;
    g_request.f[3] = y1;
    g_request.i[0] = intersect_with_current;
    Call();
}

void Ui_pop_clip_rect(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_pop_clip_rect);
    Call();
}

int32_t Ui_begin_window(void* /*user*/, const char* name, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_window);
    SetText(g_request.text, sizeof(g_request.text), name);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

void Ui_end_window(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_window);
    Call();
}

int32_t Ui_begin_popup_modal(void* /*user*/, const char* name, void* p_open, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_popup_modal);
    SetText(g_request.text, sizeof(g_request.text), name);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

int32_t Ui_begin_menu(void* /*user*/, const char* label)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_menu);
    SetText(g_request.text, sizeof(g_request.text), label);
    Call();
    return g_reply.i[0];
}

void Ui_end_menu(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_menu);
    Call();
}

int32_t Ui_menu_item(void* /*user*/, const char* label, const char* shortcut, int32_t selected, int32_t enabled)
{
    Reset(DISTIMGUI_BROKER_UI_OP_menu_item);
    SetText(g_request.text, sizeof(g_request.text), label);
    SetText(g_request.text2, sizeof(g_request.text2), shortcut);
    g_request.i[0] = selected;
    g_request.i[1] = enabled;
    Call();
    return g_reply.i[0];
}

void Ui_separator(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_separator);
    Call();
}

void Ui_spacing(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_spacing);
    Call();
}

void Ui_dummy(void* /*user*/, float width, float height)
{
    Reset(DISTIMGUI_BROKER_UI_OP_dummy);
    g_request.f[0] = width;
    g_request.f[1] = height;
    Call();
}

void Ui_set_cursor_pos_x(void* /*user*/, float local_x)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_cursor_pos_x);
    g_request.f[0] = local_x;
    Call();
}

void Ui_set_item_default_focus(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_item_default_focus);
    Call();
}

int32_t Ui_is_item_hovered(void* /*user*/, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_item_hovered);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_item_focused(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_item_focused);
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_any_item_active(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_any_item_active);
    Call();
    return g_reply.i[0];
}

uint32_t Ui_get_hovered_id(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_hovered_id);
    Call();
    return g_reply.u[0];
}

uint32_t Ui_get_id(void* /*user*/, const char* str)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_id);
    SetText(g_request.text, sizeof(g_request.text), str);
    Call();
    return g_reply.u[0];
}

void Ui_set_focus_id(void* /*user*/, uint32_t id)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_focus_id);
    g_request.u[0] = id;
    Call();
}

void Ui_set_key_owner(void* /*user*/, int32_t key, uint32_t owner_id, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_key_owner);
    g_request.i[0] = key;
    g_request.u[0] = owner_id;
    g_request.i[1] = flags;
    Call();
}

distimgui_color_rgba
Ui_color_picker4(void* /*user*/, const char* label, distimgui_color_rgba col, int32_t flags, distimgui_color_rgba ref_col, int32_t has_ref)
{
    Reset(DISTIMGUI_BROKER_UI_OP_color_picker4);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.f[0] = col.r;
    g_request.f[1] = col.g;
    g_request.f[2] = col.b;
    g_request.f[3] = col.a;
    g_request.i[0] = flags;
    g_request.f[4] = ref_col.r;
    g_request.f[5] = ref_col.g;
    g_request.f[6] = ref_col.b;
    g_request.f[7] = ref_col.a;
    g_request.i[1] = has_ref;
    Call();
    distimgui_color_rgba result;
    result.r = g_reply.f[0];
    result.g = g_reply.f[1];
    result.b = g_reply.f[2];
    result.a = g_reply.f[3];
    return result;
}

void Ui_image(void* /*user*/, uint64_t texture_id, float width, float height, float u0, float v0, float u1, float v1)
{
    Reset(DISTIMGUI_BROKER_UI_OP_image);
    g_request.u64[0] = texture_id;
    g_request.f[0] = width;
    g_request.f[1] = height;
    g_request.f[2] = u0;
    g_request.f[3] = v0;
    g_request.f[4] = u1;
    g_request.f[5] = v1;
    Call();
}

int32_t Ui_image_button(void* /*user*/,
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
    Reset(DISTIMGUI_BROKER_UI_OP_image_button);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.u64[0] = texture_id;
    g_request.f[0] = width;
    g_request.f[1] = height;
    g_request.f[2] = u0;
    g_request.f[3] = v0;
    g_request.f[4] = u1;
    g_request.f[5] = v1;
    for (int k = 0; k < 4; k++)
    {
        g_request.f[6 + k] = bg_col != nullptr ? bg_col[k] : 0.0f;
        g_request.f[10 + k] = tint_col != nullptr ? tint_col[k] : 1.0f;
    }
    Call();
    return g_reply.i[0];
}

void Ui_push_font(void* /*user*/, float font_size)
{
    Reset(DISTIMGUI_BROKER_UI_OP_push_font);
    g_request.f[0] = font_size;
    Call();
}

void Ui_pop_font(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_pop_font);
    Call();
}

uint64_t Ui_font_add_from_memory(void* /*user*/, const void* data, uint32_t size, float size_pixels, const char* name)
{
    Reset(DISTIMGUI_BROKER_UI_OP_font_add_from_memory);
    g_request.f[0] = size_pixels;
    SetText(g_request.text, sizeof(g_request.text), name);
    g_request.data_size = size;
    Call(data, size);
    return g_reply.u64[0];
}

void Ui_push_font_id(void* /*user*/, uint64_t font_id, float font_size)
{
    Reset(DISTIMGUI_BROKER_UI_OP_push_font_id);
    g_request.u64[0] = font_id;
    g_request.f[0] = font_size;
    Call();
}

void Ui_get_style(void* /*user*/, void* out_style, uint32_t size)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_style);
    g_request.u[0] = size;
    Call(nullptr, 0, out_style, size);
}

void Ui_draw_polyline(void* /*user*/, const float* xy, int32_t count, uint32_t col, float thickness, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_polyline);
    g_request.i[0] = count;
    g_request.u[0] = col;
    g_request.f[0] = thickness;
    g_request.i[1] = flags;
    g_request.data_size = static_cast<uint32_t>(count) * 2u * 4u;
    Call(xy, g_request.data_size);
}

void Ui_draw_channels_split(void* /*user*/, int32_t count)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_channels_split);
    g_request.i[0] = count;
    Call();
}

void Ui_draw_channels_set_current(void* /*user*/, int32_t channel)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_channels_set_current);
    g_request.i[0] = channel;
    Call();
}

void Ui_draw_channels_merge(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_channels_merge);
    Call();
}

distimgui_int_result Ui_checkbox(void* /*user*/, const char* label, int32_t value)
{
    Reset(DISTIMGUI_BROKER_UI_OP_checkbox);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.i[0] = value;
    Call();
    distimgui_int_result result;
    result.value = g_reply.i[0];
    result.changed = g_reply.i[1];
    return result;
}

distimgui_float_result Ui_input_float(void* /*user*/, const char* label, float value, float step, float step_fast, const char* format, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_input_float);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.f[0] = value;
    g_request.f[1] = step;
    g_request.f[2] = step_fast;
    SetText(g_request.text2, sizeof(g_request.text2), format);
    g_request.i[0] = flags;
    Call();
    distimgui_float_result result;
    result.value = g_reply.f[0];
    result.changed = g_reply.i[0];
    return result;
}

distimgui_int_result Ui_input_int(void* /*user*/, const char* label, int32_t value, int32_t step, int32_t step_fast, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_input_int);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.i[0] = value;
    g_request.i[1] = step;
    g_request.i[2] = step_fast;
    g_request.i[3] = flags;
    Call();
    distimgui_int_result result;
    result.value = g_reply.i[0];
    result.changed = g_reply.i[1];
    return result;
}

distimgui_int_result
Ui_drag_int(void* /*user*/, const char* label, int32_t value, float speed, int32_t min_value, int32_t max_value, const char* format, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_drag_int);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.i[0] = value;
    g_request.f[0] = speed;
    g_request.i[1] = min_value;
    g_request.i[2] = max_value;
    SetText(g_request.text2, sizeof(g_request.text2), format);
    g_request.i[3] = flags;
    Call();
    distimgui_int_result result;
    result.value = g_reply.i[0];
    result.changed = g_reply.i[1];
    return result;
}

distimgui_float4_result Ui_drag_float_n(void* /*user*/,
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
    Reset(DISTIMGUI_BROKER_UI_OP_drag_float_n);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.i[0] = components;
    g_request.f[0] = v0;
    g_request.f[1] = v1;
    g_request.f[2] = v2;
    g_request.f[3] = v3;
    g_request.f[4] = speed;
    g_request.f[5] = min_value;
    g_request.f[6] = max_value;
    SetText(g_request.text2, sizeof(g_request.text2), format);
    g_request.i[1] = flags;
    Call();
    distimgui_float4_result result;
    for (int k = 0; k < 4; k++)
    {
        result.value[k] = g_reply.f[k];
    }
    result.changed = g_reply.i[0];
    return result;
}

distimgui_color_rgba Ui_get_style_color_vec4(void* /*user*/, int32_t idx)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_style_color_vec4);
    g_request.i[0] = idx;
    Call();
    distimgui_color_rgba result;
    result.r = g_reply.f[0];
    result.g = g_reply.f[1];
    result.b = g_reply.f[2];
    result.a = g_reply.f[3];
    return result;
}

float Ui_get_font_baked_ascent(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_font_baked_ascent);
    Call();
    return g_reply.f[0];
}

uint64_t Ui_get_font_atlas_texture(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_font_atlas_texture);
    Call();
    return g_reply.u64[0];
}

distimgui_text_size
Ui_font_calc_text_size(void* /*user*/, uint64_t font_id, float size, float max_width, float wrap_width, const char* text, int32_t text_length)
{
    Reset(DISTIMGUI_BROKER_UI_OP_font_calc_text_size);
    g_request.u64[0] = font_id;
    g_request.f[0] = size;
    g_request.f[1] = max_width;
    g_request.f[2] = wrap_width;
    g_request.i[0] = text_length;
    const uint32_t length = text != nullptr ? (text_length >= 0 ? static_cast<uint32_t>(text_length) : static_cast<uint32_t>(std::strlen(text))) : 0u;
    g_request.data_size = length;
    Call(text, length);
    distimgui_text_size result;
    result.width = g_reply.f[0];
    result.height = g_reply.f[1];
    result.remaining_offset = g_reply.i[0];
    return result;
}

int32_t Ui_font_calc_word_wrap_position(void* /*user*/, uint64_t font_id, float size, const char* text, int32_t text_length, float wrap_width)
{
    Reset(DISTIMGUI_BROKER_UI_OP_font_calc_word_wrap_position);
    g_request.u64[0] = font_id;
    g_request.f[0] = size;
    g_request.f[1] = wrap_width;
    g_request.i[0] = text_length;
    const uint32_t length = text != nullptr ? (text_length >= 0 ? static_cast<uint32_t>(text_length) : static_cast<uint32_t>(std::strlen(text))) : 0u;
    g_request.data_size = length;
    Call(text, length);
    return g_reply.i[0];
}

int32_t Ui_state_get_int(void* /*user*/, uint32_t key, int32_t default_value)
{
    Reset(DISTIMGUI_BROKER_UI_OP_state_get_int);
    g_request.u[0] = key;
    g_request.i[0] = default_value;
    Call();
    return g_reply.i[0];
}

void Ui_state_set_int(void* /*user*/, uint32_t key, int32_t value)
{
    Reset(DISTIMGUI_BROKER_UI_OP_state_set_int);
    g_request.u[0] = key;
    g_request.i[0] = value;
    Call();
}

int32_t Ui_state_get_bool(void* /*user*/, uint32_t key, int32_t default_value)
{
    Reset(DISTIMGUI_BROKER_UI_OP_state_get_bool);
    g_request.u[0] = key;
    g_request.i[0] = default_value;
    Call();
    return g_reply.i[0];
}

void Ui_state_set_bool(void* /*user*/, uint32_t key, int32_t value)
{
    Reset(DISTIMGUI_BROKER_UI_OP_state_set_bool);
    g_request.u[0] = key;
    g_request.i[0] = value;
    Call();
}

float Ui_state_get_float(void* /*user*/, uint32_t key, float default_value)
{
    Reset(DISTIMGUI_BROKER_UI_OP_state_get_float);
    g_request.u[0] = key;
    g_request.f[0] = default_value;
    Call();
    return g_reply.f[0];
}

void Ui_state_set_float(void* /*user*/, uint32_t key, float value)
{
    Reset(DISTIMGUI_BROKER_UI_OP_state_set_float);
    g_request.u[0] = key;
    g_request.f[0] = value;
    Call();
}

void Ui_get_cursor_pos(void* /*user*/, float* x, float* y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_cursor_pos);
    Call();
    if (x != nullptr)
    {
        *x = g_reply.f[0];
    }
    if (y != nullptr)
    {
        *y = g_reply.f[1];
    }
}

float Ui_get_cursor_pos_x(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_cursor_pos_x);
    Call();
    return g_reply.f[0];
}

float Ui_get_cursor_pos_y(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_cursor_pos_y);
    Call();
    return g_reply.f[0];
}

void Ui_get_item_rect_min(void* /*user*/, float* x, float* y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_item_rect_min);
    Call();
    if (x != nullptr)
    {
        *x = g_reply.f[0];
    }
    if (y != nullptr)
    {
        *y = g_reply.f[1];
    }
}

void Ui_get_item_rect_max(void* /*user*/, float* x, float* y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_item_rect_max);
    Call();
    if (x != nullptr)
    {
        *x = g_reply.f[0];
    }
    if (y != nullptr)
    {
        *y = g_reply.f[1];
    }
}

void Ui_get_item_rect_size(void* /*user*/, float* width, float* height)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_item_rect_size);
    Call();
    if (width != nullptr)
    {
        *width = g_reply.f[0];
    }
    if (height != nullptr)
    {
        *height = g_reply.f[1];
    }
}

uint32_t Ui_get_item_id(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_item_id);
    Call();
    return g_reply.u[0];
}

int32_t Ui_get_frame_count(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_frame_count);
    Call();
    return g_reply.i[0];
}

int32_t Ui_get_mouse_clicked_count(void* /*user*/, int32_t button)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_mouse_clicked_count);
    g_request.i[0] = button;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_any_item_hovered(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_any_item_hovered);
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_item_active(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_item_active);
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_mouse_pos_valid(void* /*user*/, float x, float y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_mouse_pos_valid);
    g_request.f[0] = x;
    g_request.f[1] = y;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_rect_visible(void* /*user*/, float x0, float y0, float x1, float y1)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_rect_visible);
    g_request.f[0] = x0;
    g_request.f[1] = y0;
    g_request.f[2] = x1;
    g_request.f[3] = y1;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_mouse_drag_past_threshold(void* /*user*/, int32_t button, float threshold)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_mouse_drag_past_threshold);
    g_request.i[0] = button;
    g_request.f[0] = threshold;
    Call();
    return g_reply.i[0];
}

int32_t Ui_is_key_chord_pressed_ex(void* /*user*/, int32_t key_chord, int32_t flags, uint32_t owner_id)
{
    Reset(DISTIMGUI_BROKER_UI_OP_is_key_chord_pressed_ex);
    g_request.i[0] = key_chord;
    g_request.i[1] = flags;
    g_request.u[0] = owner_id;
    Call();
    return g_reply.i[0];
}

float Ui_get_text_line_height(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_text_line_height);
    Call();
    return g_reply.f[0];
}

float Ui_get_window_height(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_get_window_height);
    Call();
    return g_reply.f[0];
}

int32_t Ui_button_behavior(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t id, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_button_behavior);
    g_request.f[0] = x0;
    g_request.f[1] = y0;
    g_request.f[2] = x1;
    g_request.f[3] = y1;
    g_request.u[0] = id;
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

int32_t Ui_item_add(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t id, int32_t extra_flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_item_add);
    g_request.f[0] = x0;
    g_request.f[1] = y0;
    g_request.f[2] = x1;
    g_request.f[3] = y1;
    g_request.u[0] = id;
    g_request.i[0] = extra_flags;
    Call();
    return g_reply.i[0];
}

void Ui_set_active_id(void* /*user*/, uint32_t id)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_active_id);
    g_request.u[0] = id;
    Call();
}

void Ui_clear_active_id(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_clear_active_id);
    Call();
}

void Ui_keep_alive_id(void* /*user*/, uint32_t id)
{
    Reset(DISTIMGUI_BROKER_UI_OP_keep_alive_id);
    g_request.u[0] = id;
    Call();
}

void Ui_focus_current_window(void* /*user*/, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_focus_current_window);
    g_request.i[0] = flags;
    Call();
}

void Ui_error_log(void* /*user*/, const char* text)
{
    Reset(DISTIMGUI_BROKER_UI_OP_error_log);
    const uint32_t length = text != nullptr ? static_cast<uint32_t>(std::strlen(text)) : 0u;
    g_request.data_size = length;
    Call(text, length);
}

void Ui_render_arrow(void* /*user*/, float x, float y, uint32_t col, int32_t dir, float scale)
{
    Reset(DISTIMGUI_BROKER_UI_OP_render_arrow);
    g_request.f[0] = x;
    g_request.f[1] = y;
    g_request.u[0] = col;
    g_request.i[0] = dir;
    g_request.f[2] = scale;
    Call();
}

int32_t Ui_begin_combo(void* /*user*/, const char* label, const char* preview, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_combo);
    SetText(g_request.text, sizeof(g_request.text), label);
    SetText(g_request.text2, sizeof(g_request.text2), preview);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

void Ui_end_combo(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_combo);
    Call();
}

int32_t Ui_begin_tab_bar(void* /*user*/, const char* str_id, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_tab_bar);
    SetText(g_request.text, sizeof(g_request.text), str_id);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

void Ui_end_tab_bar(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_tab_bar);
    Call();
}

int32_t Ui_begin_tab_item(void* /*user*/, const char* label, int32_t p_open_value, int32_t has_p_open, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_tab_item);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.i[0] = p_open_value;
    g_request.i[1] = has_p_open;
    g_request.i[2] = flags;
    Call();
    return g_reply.i[0];
}

void Ui_end_tab_item(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_tab_item);
    Call();
}

int32_t Ui_tab_item_button(void* /*user*/, const char* label, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_tab_item_button);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

int32_t Ui_begin_table(void* /*user*/, const char* str_id, int32_t columns, int32_t flags, float outer_w, float outer_h, float inner_width)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_table);
    SetText(g_request.text, sizeof(g_request.text), str_id);
    g_request.i[0] = columns;
    g_request.i[1] = flags;
    g_request.f[0] = outer_w;
    g_request.f[1] = outer_h;
    g_request.f[2] = inner_width;
    Call();
    return g_reply.i[0];
}

void Ui_end_table(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_table);
    Call();
}

void Ui_table_next_row(void* /*user*/, int32_t flags, float min_row_height)
{
    Reset(DISTIMGUI_BROKER_UI_OP_table_next_row);
    g_request.i[0] = flags;
    g_request.f[0] = min_row_height;
    Call();
}

int32_t Ui_table_next_column(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_table_next_column);
    Call();
    return g_reply.i[0];
}

int32_t Ui_collapsing_header(void* /*user*/, const char* label, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_collapsing_header);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.i[0] = flags;
    Call();
    return g_reply.i[0];
}

void Ui_set_next_item_open(void* /*user*/, int32_t is_open, int32_t cond)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_next_item_open);
    g_request.i[0] = is_open;
    g_request.i[1] = cond;
    Call();
}

int32_t Ui_selectable(void* /*user*/, const char* label, int32_t selected, int32_t flags, float width, float height)
{
    Reset(DISTIMGUI_BROKER_UI_OP_selectable);
    SetText(g_request.text, sizeof(g_request.text), label);
    g_request.i[0] = selected;
    g_request.i[1] = flags;
    g_request.f[0] = width;
    g_request.f[1] = height;
    Call();
    return g_reply.i[0];
}

int32_t Ui_small_button(void* /*user*/, const char* label)
{
    Reset(DISTIMGUI_BROKER_UI_OP_small_button);
    SetText(g_request.text, sizeof(g_request.text), label);
    Call();
    return g_reply.i[0];
}

int32_t Ui_arrow_button(void* /*user*/, const char* str_id, int32_t dir)
{
    Reset(DISTIMGUI_BROKER_UI_OP_arrow_button);
    SetText(g_request.text, sizeof(g_request.text), str_id);
    g_request.i[0] = dir;
    Call();
    return g_reply.i[0];
}

void Ui_bullet(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_bullet);
    Call();
}

void Ui_new_line(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_new_line);
    Call();
}

void Ui_begin_group(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_begin_group);
    Call();
}

void Ui_end_group(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_end_group);
    Call();
}

void Ui_indent(void* /*user*/, float width)
{
    Reset(DISTIMGUI_BROKER_UI_OP_indent);
    g_request.f[0] = width;
    Call();
}

void Ui_unindent(void* /*user*/, float width)
{
    Reset(DISTIMGUI_BROKER_UI_OP_unindent);
    g_request.f[0] = width;
    Call();
}

void Ui_align_text_to_frame_padding(void* /*user*/)
{
    Reset(DISTIMGUI_BROKER_UI_OP_align_text_to_frame_padding);
    Call();
}

void Ui_set_cursor_pos(void* /*user*/, float x, float y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_cursor_pos);
    g_request.f[0] = x;
    g_request.f[1] = y;
    Call();
}

void Ui_set_cursor_pos_y(void* /*user*/, float y)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_cursor_pos_y);
    g_request.f[0] = y;
    Call();
}

void Ui_set_tooltip(void* /*user*/, const char* text)
{
    Reset(DISTIMGUI_BROKER_UI_OP_set_tooltip);
    const uint32_t length = text != nullptr ? static_cast<uint32_t>(std::strlen(text)) : 0u;
    g_request.data_size = length;
    Call(text, length);
}

void Ui_text_disabled(void* /*user*/, const char* text)
{
    Reset(DISTIMGUI_BROKER_UI_OP_text_disabled);
    const uint32_t length = text != nullptr ? static_cast<uint32_t>(std::strlen(text)) : 0u;
    g_request.data_size = length;
    Call(text, length);
}

void Ui_text_wrapped(void* /*user*/, const char* text)
{
    Reset(DISTIMGUI_BROKER_UI_OP_text_wrapped);
    const uint32_t length = text != nullptr ? static_cast<uint32_t>(std::strlen(text)) : 0u;
    g_request.data_size = length;
    Call(text, length);
}

int32_t Ui_text_link(void* /*user*/, const char* label)
{
    Reset(DISTIMGUI_BROKER_UI_OP_text_link);
    SetText(g_request.text, sizeof(g_request.text), label);
    Call();
    return g_reply.i[0];
}

int32_t Ui_input_text_with_hint(void* /*user*/, const char* label, const char* hint, const char* initial_text, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_input_text_with_hint);
    SetText(g_request.text, sizeof(g_request.text), label);
    SetText(g_request.text2, sizeof(g_request.text2), hint);
    g_request.i[0] = flags;
    const uint32_t length = initial_text != nullptr ? static_cast<uint32_t>(std::strlen(initial_text)) : 0u;
    g_request.data_size = length;
    Call(initial_text, length);
    return g_reply.i[0];
}

void Ui_draw_convex_poly_filled(void* /*user*/, const float* xy, int32_t count, uint32_t col, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_convex_poly_filled);
    g_request.i[0] = count;
    g_request.u[0] = col;
    g_request.i[1] = flags;
    g_request.data_size = static_cast<uint32_t>(count) * 2u * 4u;
    Call(xy, g_request.data_size);
}

void Ui_draw_concave_poly_filled(void* /*user*/, const float* xy, int32_t count, uint32_t col)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_concave_poly_filled);
    g_request.i[0] = count;
    g_request.u[0] = col;
    g_request.data_size = static_cast<uint32_t>(count) * 2u * 4u;
    Call(xy, g_request.data_size);
}

void Ui_draw_ellipse(
    void* /*user*/, float cx, float cy, float rx, float ry, uint32_t col, float rot, int32_t segments, float thickness, int32_t flags)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_ellipse);
    g_request.f[0] = cx;
    g_request.f[1] = cy;
    g_request.f[2] = rx;
    g_request.f[3] = ry;
    g_request.u[0] = col;
    g_request.f[4] = rot;
    g_request.i[0] = segments;
    g_request.f[5] = thickness;
    g_request.i[1] = flags;
    Call();
}

void Ui_draw_ellipse_filled(void* /*user*/, float cx, float cy, float rx, float ry, uint32_t col, float rot, int32_t segments)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_ellipse_filled);
    g_request.f[0] = cx;
    g_request.f[1] = cy;
    g_request.f[2] = rx;
    g_request.f[3] = ry;
    g_request.u[0] = col;
    g_request.f[4] = rot;
    g_request.i[0] = segments;
    Call();
}

void Ui_draw_triangle_filled(void* /*user*/, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t col)
{
    Reset(DISTIMGUI_BROKER_UI_OP_draw_triangle_filled);
    g_request.f[0] = x1;
    g_request.f[1] = y1;
    g_request.f[2] = x2;
    g_request.f[3] = y2;
    g_request.f[4] = x3;
    g_request.f[5] = y3;
    g_request.u[0] = col;
    Call();
}

void Ui_draw_text_font(void* /*user*/,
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
    Reset(DISTIMGUI_BROKER_UI_OP_draw_text_font);
    g_request.u64[0] = font_id;
    g_request.f[0] = size;
    g_request.f[1] = x;
    g_request.f[2] = y;
    g_request.f[3] = wrap_width;
    g_request.u[0] = col;
    g_request.i[0] = clip_rect != nullptr ? 1 : 0;
    g_request.i[1] = text_length;
    if (clip_rect != nullptr)
    {
        g_request.f[4] = clip_rect[0];
        g_request.f[5] = clip_rect[1];
        g_request.f[6] = clip_rect[2];
        g_request.f[7] = clip_rect[3];
    }
    const uint32_t length = text != nullptr ? (text_length >= 0 ? static_cast<uint32_t>(text_length) : static_cast<uint32_t>(std::strlen(text))) : 0u;
    g_request.data_size = length;
    Call(text, length);
}

const distimgui_ui_tunnel g_tunnel = {
    sizeof(distimgui_ui_tunnel),
    DISTIMGUI_UI_TUNNEL_VERSION,
    &Ui_get_frame_state,
    &Ui_set_want_capture_mouse,
    &Ui_begin_child,
    &Ui_end_child,
    &Ui_begin_disabled,
    &Ui_end_disabled,
    &Ui_begin_popup,
    &Ui_end_popup,
    &Ui_begin_tooltip,
    &Ui_end_tooltip,
    &Ui_close_current_popup,
    &Ui_open_popup,
    &Ui_is_popup_open,
    &Ui_button,
    &Ui_invisible_button,
    &Ui_input_text,
    &Ui_input_text_result,
    &Ui_input_text_clear,
    &Ui_text_unformatted,
    &Ui_same_line,
    &Ui_set_next_item_width,
    &Ui_set_next_window_content_size,
    &Ui_set_next_window_pos,
    &Ui_set_next_window_size,
    &Ui_set_next_window_focus,
    &Ui_set_next_window_bg_alpha,
    &Ui_set_scroll_here_y,
    &Ui_set_scroll_x,
    &Ui_set_scroll_y,
    &Ui_set_cursor_screen_pos,
    &Ui_set_keyboard_focus_here,
    &Ui_set_window_focus,
    &Ui_set_mouse_cursor,
    &Ui_set_next_frame_want_capture_keyboard,
    &Ui_bring_current_window_to_front,
    &Ui_get_content_region_avail,
    &Ui_get_cursor_screen_pos,
    &Ui_get_scroll_x,
    &Ui_get_scroll_y,
    &Ui_get_scroll_max_y,
    &Ui_get_window_pos,
    &Ui_get_window_size,
    &Ui_get_window_width,
    &Ui_get_frame_height,
    &Ui_get_frame_height_with_spacing,
    &Ui_get_text_line_height_with_spacing,
    &Ui_get_font_size,
    &Ui_get_time,
    &Ui_get_window_scrollbar_rect,
    &Ui_calc_text_size,
    &Ui_get_color_u32_idx,
    &Ui_get_color_u32_col,
    &Ui_push_style_color_vec4,
    &Ui_push_style_color_u32,
    &Ui_pop_style_color,
    &Ui_push_style_var_vec2,
    &Ui_pop_style_var,
    &Ui_push_id,
    &Ui_pop_id,
    &Ui_is_item_clicked,
    &Ui_is_item_deactivated,
    &Ui_is_item_visible,
    &Ui_is_window_appearing,
    &Ui_is_window_focused,
    &Ui_is_window_hovered,
    &Ui_is_mouse_clicked,
    &Ui_is_mouse_double_clicked,
    &Ui_is_mouse_down,
    &Ui_is_mouse_released,
    &Ui_is_mouse_dragging,
    &Ui_get_mouse_drag_delta,
    &Ui_reset_mouse_drag_delta,
    &Ui_is_mouse_hovering_rect,
    &Ui_get_mouse_pos,
    &Ui_is_key_down,
    &Ui_is_key_pressed,
    &Ui_is_key_chord_pressed,
    &Ui_shortcut,
    &Ui_draw_rect_filled,
    &Ui_draw_rect,
    &Ui_draw_line,
    &Ui_draw_circle,
    &Ui_draw_circle_filled,
    &Ui_draw_triangle,
    &Ui_draw_text,
    &Ui_draw_glyph,
    &Ui_push_clip_rect,
    &Ui_pop_clip_rect,
    &Ui_begin_window,
    &Ui_end_window,
    &Ui_begin_popup_modal,
    &Ui_begin_menu,
    &Ui_end_menu,
    &Ui_menu_item,
    &Ui_separator,
    &Ui_spacing,
    &Ui_dummy,
    &Ui_set_cursor_pos_x,
    &Ui_set_item_default_focus,
    &Ui_is_item_hovered,
    &Ui_is_item_focused,
    &Ui_is_any_item_active,
    &Ui_get_hovered_id,
    &Ui_get_id,
    &Ui_set_focus_id,
    &Ui_set_key_owner,
    &Ui_color_picker4,
    &Ui_image,
    &Ui_image_button,
    &Ui_push_font,
    &Ui_pop_font,
    &Ui_font_add_from_memory,
    &Ui_push_font_id,
    &Ui_get_style,
    &Ui_draw_polyline,
    &Ui_draw_channels_split,
    &Ui_draw_channels_set_current,
    &Ui_draw_channels_merge,
    &Ui_checkbox,
    &Ui_input_float,
    &Ui_input_int,
    &Ui_drag_int,
    &Ui_drag_float_n,
    &Ui_get_style_color_vec4,
    &Ui_get_font_baked_ascent,
    &Ui_get_font_atlas_texture,
    &Ui_font_calc_text_size,
    &Ui_font_calc_word_wrap_position,
    &Ui_state_get_int,
    &Ui_state_set_int,
    &Ui_state_get_bool,
    &Ui_state_set_bool,
    &Ui_state_get_float,
    &Ui_state_set_float,
    &Ui_get_cursor_pos,
    &Ui_get_cursor_pos_x,
    &Ui_get_cursor_pos_y,
    &Ui_get_item_rect_min,
    &Ui_get_item_rect_max,
    &Ui_get_item_rect_size,
    &Ui_get_item_id,
    &Ui_get_frame_count,
    &Ui_get_mouse_clicked_count,
    &Ui_is_any_item_hovered,
    &Ui_is_item_active,
    &Ui_is_mouse_pos_valid,
    &Ui_is_rect_visible,
    &Ui_is_mouse_drag_past_threshold,
    &Ui_is_key_chord_pressed_ex,
    &Ui_get_text_line_height,
    &Ui_get_window_height,
    &Ui_button_behavior,
    &Ui_item_add,
    &Ui_set_active_id,
    &Ui_clear_active_id,
    &Ui_keep_alive_id,
    &Ui_focus_current_window,
    &Ui_error_log,
    &Ui_render_arrow,
    &Ui_begin_combo,
    &Ui_end_combo,
    &Ui_begin_tab_bar,
    &Ui_end_tab_bar,
    &Ui_begin_tab_item,
    &Ui_end_tab_item,
    &Ui_tab_item_button,
    &Ui_begin_table,
    &Ui_end_table,
    &Ui_table_next_row,
    &Ui_table_next_column,
    &Ui_collapsing_header,
    &Ui_set_next_item_open,
    &Ui_selectable,
    &Ui_small_button,
    &Ui_arrow_button,
    &Ui_bullet,
    &Ui_new_line,
    &Ui_begin_group,
    &Ui_end_group,
    &Ui_indent,
    &Ui_unindent,
    &Ui_align_text_to_frame_padding,
    &Ui_set_cursor_pos,
    &Ui_set_cursor_pos_y,
    &Ui_set_tooltip,
    &Ui_text_disabled,
    &Ui_text_wrapped,
    &Ui_text_link,
    &Ui_input_text_with_hint,
    &Ui_draw_convex_poly_filled,
    &Ui_draw_concave_poly_filled,
    &Ui_draw_ellipse,
    &Ui_draw_ellipse_filled,
    &Ui_draw_triangle_filled,
    &Ui_draw_text_font,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
};
}  // namespace

extern "C" const distimgui_ui_tunnel* distimgui_broker_ui_tunnel(void)
{
    return &g_tunnel;
}
