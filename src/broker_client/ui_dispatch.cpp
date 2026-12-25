// Host side of the UI tunnel over the broker: executes a UI call sent by the broker process on the
// host's Dear ImGui context and writes the reply into the shared block. Generated from the UI
// tunnel signature list.

#include "imgui.h"
#include "imgui_internal.h"

#include "host/distimgui_broker_protocol.h"
#include "host/distimgui_broker_ui_ops.h"
#include "host/distimgui_host.h"
#include "host/distimgui_ui_tunnel.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace
{
inline uint32_t Align8(uint32_t value)
{
    return (value + 7u) & ~7u;
}

inline std::string BlobString(const std::vector<uint8_t>& blob)
{
    return blob.empty() ? std::string() : std::string(reinterpret_cast<const char*>(blob.data()), blob.size());
}
}  // namespace

void BrokerUiDispatch(distimgui_broker_shm* shm, HANDLE req_event)
{
    uint8_t* raw = shm->payload.raw;
    distimgui_broker_ui_request req;
    std::memcpy(&req, raw, sizeof(req));
    const uint32_t request_offset = Align8(static_cast<uint32_t>(sizeof(distimgui_broker_ui_request)));
    std::vector<uint8_t> req_blob;
    if (req.data_size != 0u && request_offset + req.data_size <= static_cast<uint32_t>(sizeof(shm->payload.raw)))
    {
        req_blob.assign(raw + request_offset, raw + request_offset + req.data_size);
    }
    distimgui_broker_ui_reply rep;
    std::memset(&rep, 0, sizeof(rep));
    const uint32_t reply_offset = Align8(static_cast<uint32_t>(sizeof(distimgui_broker_ui_reply)));
    uint8_t* reply_blob = raw + reply_offset;
    const uint32_t reply_capacity = static_cast<uint32_t>(sizeof(shm->payload.raw)) - reply_offset;
    (void)reply_capacity;
    const distimgui_ui_tunnel* ui = distimgui_host_ui_tunnel();
    void* user = nullptr;
    (void)req_blob;

    switch (req.op)
    {
        case DISTIMGUI_BROKER_UI_OP_get_frame_state:
        {
            distimgui_ui_frame_state state;
            std::memset(&state, 0, sizeof(state));
            state.struct_size = sizeof(state);
            ui->get_frame_state(user, &state);
            std::memcpy(reply_blob, &state, sizeof(state));
            rep.data_size = sizeof(state);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_want_capture_mouse:
        {
            ui->set_want_capture_mouse(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_child:
        {
            rep.i[0] = ui->begin_child(user, req.text, req.f[0], req.f[1], req.i[0], req.i[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_child:
        {
            ui->end_child(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_disabled:
        {
            ui->begin_disabled(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_disabled:
        {
            ui->end_disabled(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_popup:
        {
            rep.i[0] = ui->begin_popup(user, req.text, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_popup:
        {
            ui->end_popup(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_tooltip:
        {
            rep.i[0] = ui->begin_tooltip(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_tooltip:
        {
            ui->end_tooltip(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_close_current_popup:
        {
            ui->close_current_popup(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_open_popup:
        {
            ui->open_popup(user, req.text, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_popup_open:
        {
            rep.i[0] = ui->is_popup_open(user, req.text, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_button:
        {
            rep.i[0] = ui->button(user, req.text, req.f[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_invisible_button:
        {
            rep.i[0] = ui->invisible_button(user, req.text, req.f[0], req.f[1], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_input_text:
        {
            rep.i[0] = ui->input_text(user, req.text, req.text2, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_input_text_result:
        {
            uint32_t length = 0;
            const char* result = ui->input_text_result(user, &length);
            if (result != nullptr)
            {
                const uint32_t copy = length < sizeof(rep.text) - 1u ? length : static_cast<uint32_t>(sizeof(rep.text) - 1u);
                std::memcpy(rep.text, result, copy);
                rep.text[copy] = '\0';
                rep.text_length = copy;
            }
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_input_text_clear:
        {
            ui->input_text_clear(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_text_unformatted:
        {
            const char* text = req.text;
            const char* text_end = req.i[0] >= 0 ? req.text + req.i[0] : nullptr;
            ui->text_unformatted(user, text, text_end);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_same_line:
        {
            ui->same_line(user, req.f[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_next_item_width:
        {
            ui->set_next_item_width(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_next_window_content_size:
        {
            ui->set_next_window_content_size(user, req.f[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_next_window_pos:
        {
            ui->set_next_window_pos(user, req.f[0], req.f[1], req.i[0], req.f[2], req.f[3]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_next_window_size:
        {
            ui->set_next_window_size(user, req.f[0], req.f[1], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_next_window_focus:
        {
            ui->set_next_window_focus(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_next_window_bg_alpha:
        {
            ui->set_next_window_bg_alpha(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_scroll_here_y:
        {
            ui->set_scroll_here_y(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_scroll_x:
        {
            ui->set_scroll_x(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_scroll_y:
        {
            ui->set_scroll_y(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_cursor_screen_pos:
        {
            ui->set_cursor_screen_pos(user, req.f[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_keyboard_focus_here:
        {
            ui->set_keyboard_focus_here(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_window_focus:
        {
            ui->set_window_focus(user, req.i[0] != 0 ? req.text : nullptr);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_mouse_cursor:
        {
            ui->set_mouse_cursor(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_next_frame_want_capture_keyboard:
        {
            ui->set_next_frame_want_capture_keyboard(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_bring_current_window_to_front:
        {
            ui->bring_current_window_to_front(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_content_region_avail:
        {
            float width = 0.0f, height = 0.0f;
            ui->get_content_region_avail(user, &width, &height);
            rep.f[0] = width;
            rep.f[1] = height;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_cursor_screen_pos:
        {
            float x = 0.0f, y = 0.0f;
            ui->get_cursor_screen_pos(user, &x, &y);
            rep.f[0] = x;
            rep.f[1] = y;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_scroll_x:
        {
            rep.f[0] = ui->get_scroll_x(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_scroll_y:
        {
            rep.f[0] = ui->get_scroll_y(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_scroll_max_y:
        {
            rep.f[0] = ui->get_scroll_max_y(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_window_pos:
        {
            float x = 0.0f, y = 0.0f;
            ui->get_window_pos(user, &x, &y);
            rep.f[0] = x;
            rep.f[1] = y;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_window_size:
        {
            float width = 0.0f, height = 0.0f;
            ui->get_window_size(user, &width, &height);
            rep.f[0] = width;
            rep.f[1] = height;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_window_width:
        {
            rep.f[0] = ui->get_window_width(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_frame_height:
        {
            rep.f[0] = ui->get_frame_height(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_frame_height_with_spacing:
        {
            rep.f[0] = ui->get_frame_height_with_spacing(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_text_line_height_with_spacing:
        {
            rep.f[0] = ui->get_text_line_height_with_spacing(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_font_size:
        {
            rep.f[0] = ui->get_font_size(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_time:
        {
            rep.f[0] = static_cast<float>(ui->get_time(user));
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_window_scrollbar_rect:
        {
            float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
            ui->get_window_scrollbar_rect(user, req.i[0], &x0, &y0, &x1, &y1);
            rep.f[0] = x0;
            rep.f[1] = y0;
            rep.f[2] = x1;
            rep.f[3] = y1;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_calc_text_size:
        {
            const char* text_end = req.i[0] >= 0 ? req.text + req.i[0] : nullptr;
            float width = 0.0f, height = 0.0f;
            ui->calc_text_size(user, req.text, text_end, req.i[1], req.f[0], &width, &height);
            rep.f[0] = width;
            rep.f[1] = height;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_color_u32_idx:
        {
            rep.u[0] = ui->get_color_u32_idx(user, req.i[0], req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_color_u32_col:
        {
            rep.u[0] = ui->get_color_u32_col(user, req.u[0], req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_push_style_color_vec4:
        {
            ui->push_style_color_vec4(user, req.i[0], req.f[0], req.f[1], req.f[2], req.f[3]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_push_style_color_u32:
        {
            ui->push_style_color_u32(user, req.i[0], req.u[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_pop_style_color:
        {
            ui->pop_style_color(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_push_style_var_vec2:
        {
            ui->push_style_var_vec2(user, req.i[0], req.f[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_pop_style_var:
        {
            ui->pop_style_var(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_push_id:
        {
            ui->push_id(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_pop_id:
        {
            ui->pop_id(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_item_clicked:
        {
            rep.i[0] = ui->is_item_clicked(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_item_deactivated:
        {
            rep.i[0] = ui->is_item_deactivated(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_item_visible:
        {
            rep.i[0] = ui->is_item_visible(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_window_appearing:
        {
            rep.i[0] = ui->is_window_appearing(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_window_focused:
        {
            rep.i[0] = ui->is_window_focused(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_window_hovered:
        {
            rep.i[0] = ui->is_window_hovered(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_mouse_clicked:
        {
            rep.i[0] = ui->is_mouse_clicked(user, req.i[0], req.i[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_mouse_double_clicked:
        {
            rep.i[0] = ui->is_mouse_double_clicked(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_mouse_down:
        {
            rep.i[0] = ui->is_mouse_down(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_mouse_released:
        {
            rep.i[0] = ui->is_mouse_released(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_mouse_dragging:
        {
            rep.i[0] = ui->is_mouse_dragging(user, req.i[0], req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_mouse_drag_delta:
        {
            float dx = 0.0f, dy = 0.0f;
            ui->get_mouse_drag_delta(user, req.i[0], req.f[0], &dx, &dy);
            rep.f[0] = dx;
            rep.f[1] = dy;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_reset_mouse_drag_delta:
        {
            ui->reset_mouse_drag_delta(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_mouse_hovering_rect:
        {
            rep.i[0] = ui->is_mouse_hovering_rect(user, req.f[0], req.f[1], req.f[2], req.f[3], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_mouse_pos:
        {
            float x = 0.0f, y = 0.0f;
            ui->get_mouse_pos(user, &x, &y);
            rep.f[0] = x;
            rep.f[1] = y;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_key_down:
        {
            rep.i[0] = ui->is_key_down(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_key_pressed:
        {
            rep.i[0] = ui->is_key_pressed(user, req.i[0], req.i[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_key_chord_pressed:
        {
            rep.i[0] = ui->is_key_chord_pressed(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_shortcut:
        {
            rep.i[0] = ui->shortcut(user, req.i[0], req.i[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_rect_filled:
        {
            ui->draw_rect_filled(user, req.f[0], req.f[1], req.f[2], req.f[3], req.u[0], req.f[4], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_rect:
        {
            ui->draw_rect(user, req.f[0], req.f[1], req.f[2], req.f[3], req.u[0], req.f[4], req.f[5], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_line:
        {
            ui->draw_line(user, req.f[0], req.f[1], req.f[2], req.f[3], req.u[0], req.f[4], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_circle:
        {
            ui->draw_circle(user, req.f[0], req.f[1], req.f[2], req.u[0], req.i[0], req.f[3]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_circle_filled:
        {
            ui->draw_circle_filled(user, req.f[0], req.f[1], req.f[2], req.u[0], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_triangle:
        {
            ui->draw_triangle(user, req.f[0], req.f[1], req.f[2], req.f[3], req.f[4], req.f[5], req.u[0], req.f[6], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_text:
        {
            const char* text_end = req.i[0] >= 0 ? req.text + req.i[0] : nullptr;
            ui->draw_text(user, req.f[0], req.f[1], req.u[0], req.text, text_end);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_glyph:
        {
            ui->draw_glyph(user, req.f[0], req.f[1], req.f[2], req.u[0], req.u[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_push_clip_rect:
        {
            ui->push_clip_rect(user, req.f[0], req.f[1], req.f[2], req.f[3], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_pop_clip_rect:
        {
            ui->pop_clip_rect(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_window:
        {
            rep.i[0] = ui->begin_window(user, req.text, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_window:
        {
            ui->end_window(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_popup_modal:
        {
            rep.i[0] = ui->begin_popup_modal(user, req.text, nullptr, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_menu:
        {
            rep.i[0] = ui->begin_menu(user, req.text);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_menu:
        {
            ui->end_menu(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_menu_item:
        {
            rep.i[0] = ui->menu_item(user, req.text, req.i[0] != 0 || req.text2[0] != '\0' ? req.text2 : nullptr, req.i[0], req.i[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_separator:
        {
            ui->separator(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_spacing:
        {
            ui->spacing(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_dummy:
        {
            ui->dummy(user, req.f[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_cursor_pos_x:
        {
            ui->set_cursor_pos_x(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_item_default_focus:
        {
            ui->set_item_default_focus(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_item_hovered:
        {
            rep.i[0] = ui->is_item_hovered(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_item_focused:
        {
            rep.i[0] = ui->is_item_focused(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_any_item_active:
        {
            rep.i[0] = ui->is_any_item_active(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_hovered_id:
        {
            rep.u[0] = ui->get_hovered_id(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_id:
        {
            rep.u[0] = ui->get_id(user, req.text);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_focus_id:
        {
            ui->set_focus_id(user, req.u[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_key_owner:
        {
            ui->set_key_owner(user, req.i[0], req.u[0], req.i[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_color_picker4:
        {
            distimgui_color_rgba col;
            col.r = req.f[0];
            col.g = req.f[1];
            col.b = req.f[2];
            col.a = req.f[3];
            distimgui_color_rgba ref_col;
            ref_col.r = req.f[4];
            ref_col.g = req.f[5];
            ref_col.b = req.f[6];
            ref_col.a = req.f[7];
            const distimgui_color_rgba result = ui->color_picker4(user, req.text, col, req.i[0], ref_col, req.i[1]);
            rep.f[0] = result.r;
            rep.f[1] = result.g;
            rep.f[2] = result.b;
            rep.f[3] = result.a;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_image:
        {
            ui->image(user, req.u64[0], req.f[0], req.f[1], req.f[2], req.f[3], req.f[4], req.f[5]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_image_button:
        {
            const float bg[4] = {req.f[6], req.f[7], req.f[8], req.f[9]};
            const float tint[4] = {req.f[10], req.f[11], req.f[12], req.f[13]};
            rep.i[0] = ui->image_button(user, req.text, req.u64[0], req.f[0], req.f[1], req.f[2], req.f[3], req.f[4], req.f[5], bg, tint);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_push_font:
        {
            ui->push_font(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_pop_font:
        {
            ui->pop_font(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_font_add_from_memory:
        {
            uint64_t font_id = 0;
            if (req.data_size <= req_blob.size())
            {
                font_id = ui->font_add_from_memory(user, req_blob.data(), req.data_size, req.f[0], req.text);
            }
            rep.u64[0] = font_id;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_push_font_id:
        {
            ui->push_font_id(user, req.u64[0], req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_style:
        {
            const uint32_t copy = req.u[0] < static_cast<uint32_t>(sizeof(ImGuiStyle)) ? req.u[0] : static_cast<uint32_t>(sizeof(ImGuiStyle));
            ui->get_style(user, reply_blob, req.u[0]);
            rep.data_size = copy;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_polyline:
        {
            const uint32_t bytes = static_cast<uint32_t>(req.i[0]) * 2u * 4u;
            if (bytes <= req_blob.size())
            {
                ui->draw_polyline(user, reinterpret_cast<const float*>(req_blob.data()), req.i[0], req.u[0], req.f[0], req.i[1]);
            }
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_channels_split:
        {
            ui->draw_channels_split(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_channels_set_current:
        {
            ui->draw_channels_set_current(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_channels_merge:
        {
            ui->draw_channels_merge(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_checkbox:
        {
            const distimgui_int_result result = ui->checkbox(user, req.text, req.i[0]);
            rep.i[0] = result.value;
            rep.i[1] = result.changed;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_input_float:
        {
            const distimgui_float_result result =
                ui->input_float(user, req.text, req.f[0], req.f[1], req.f[2], req.text2[0] != '\0' ? req.text2 : nullptr, req.i[0]);
            rep.f[0] = result.value;
            rep.i[0] = result.changed;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_input_int:
        {
            const distimgui_int_result result = ui->input_int(user, req.text, req.i[0], req.i[1], req.i[2], req.i[3]);
            rep.i[0] = result.value;
            rep.i[1] = result.changed;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_drag_int:
        {
            const distimgui_int_result result =
                ui->drag_int(user, req.text, req.i[0], req.f[0], req.i[1], req.i[2], req.text2[0] != '\0' ? req.text2 : nullptr, req.i[3]);
            rep.i[0] = result.value;
            rep.i[1] = result.changed;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_drag_float_n:
        {
            const distimgui_float4_result result = ui->drag_float_n(user,
                                                                    req.text,
                                                                    req.i[0],
                                                                    req.f[0],
                                                                    req.f[1],
                                                                    req.f[2],
                                                                    req.f[3],
                                                                    req.f[4],
                                                                    req.f[5],
                                                                    req.f[6],
                                                                    req.text2[0] != '\0' ? req.text2 : nullptr,
                                                                    req.i[1]);
            for (int k = 0; k < 4; k++)
            {
                rep.f[k] = result.value[k];
            }
            rep.i[0] = result.changed;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_style_color_vec4:
        {
            const distimgui_color_rgba color = ui->get_style_color_vec4(user, req.i[0]);
            rep.f[0] = color.r;
            rep.f[1] = color.g;
            rep.f[2] = color.b;
            rep.f[3] = color.a;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_font_baked_ascent:
        {
            rep.f[0] = ui->get_font_baked_ascent(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_font_atlas_texture:
        {
            rep.u64[0] = ui->get_font_atlas_texture(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_font_calc_text_size:
        {
            const std::string text = BlobString(req_blob);
            const distimgui_text_size result = ui->font_calc_text_size(user, req.u64[0], req.f[0], req.f[1], req.f[2], text.c_str(), req.i[0]);
            rep.f[0] = result.width;
            rep.f[1] = result.height;
            rep.i[0] = result.remaining_offset;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_font_calc_word_wrap_position:
        {
            const std::string text = BlobString(req_blob);
            rep.i[0] = ui->font_calc_word_wrap_position(user, req.u64[0], req.f[0], text.c_str(), req.i[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_state_get_int:
        {
            rep.i[0] = ui->state_get_int(user, req.u[0], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_state_set_int:
        {
            ui->state_set_int(user, req.u[0], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_state_get_bool:
        {
            rep.i[0] = ui->state_get_bool(user, req.u[0], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_state_set_bool:
        {
            ui->state_set_bool(user, req.u[0], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_state_get_float:
        {
            rep.f[0] = ui->state_get_float(user, req.u[0], req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_state_set_float:
        {
            ui->state_set_float(user, req.u[0], req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_cursor_pos:
        {
            float x = 0.0f;
            float y = 0.0f;
            ui->get_cursor_pos(user, &x, &y);
            rep.f[0] = x;
            rep.f[1] = y;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_cursor_pos_x:
        {
            rep.f[0] = ui->get_cursor_pos_x(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_cursor_pos_y:
        {
            rep.f[0] = ui->get_cursor_pos_y(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_item_rect_min:
        {
            float x = 0.0f;
            float y = 0.0f;
            ui->get_item_rect_min(user, &x, &y);
            rep.f[0] = x;
            rep.f[1] = y;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_item_rect_max:
        {
            float x = 0.0f;
            float y = 0.0f;
            ui->get_item_rect_max(user, &x, &y);
            rep.f[0] = x;
            rep.f[1] = y;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_item_rect_size:
        {
            float width = 0.0f;
            float height = 0.0f;
            ui->get_item_rect_size(user, &width, &height);
            rep.f[0] = width;
            rep.f[1] = height;
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_item_id:
        {
            rep.u[0] = ui->get_item_id(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_frame_count:
        {
            rep.i[0] = ui->get_frame_count(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_mouse_clicked_count:
        {
            rep.i[0] = ui->get_mouse_clicked_count(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_any_item_hovered:
        {
            rep.i[0] = ui->is_any_item_hovered(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_item_active:
        {
            rep.i[0] = ui->is_item_active(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_mouse_pos_valid:
        {
            rep.i[0] = ui->is_mouse_pos_valid(user, req.f[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_rect_visible:
        {
            rep.i[0] = ui->is_rect_visible(user, req.f[0], req.f[1], req.f[2], req.f[3]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_mouse_drag_past_threshold:
        {
            rep.i[0] = ui->is_mouse_drag_past_threshold(user, req.i[0], req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_is_key_chord_pressed_ex:
        {
            rep.i[0] = ui->is_key_chord_pressed_ex(user, req.i[0], req.i[1], req.u[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_text_line_height:
        {
            rep.f[0] = ui->get_text_line_height(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_get_window_height:
        {
            rep.f[0] = ui->get_window_height(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_button_behavior:
        {
            rep.i[0] = ui->button_behavior(user, req.f[0], req.f[1], req.f[2], req.f[3], req.u[0], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_item_add:
        {
            rep.i[0] = ui->item_add(user, req.f[0], req.f[1], req.f[2], req.f[3], req.u[0], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_active_id:
        {
            ui->set_active_id(user, req.u[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_clear_active_id:
        {
            ui->clear_active_id(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_keep_alive_id:
        {
            ui->keep_alive_id(user, req.u[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_focus_current_window:
        {
            ui->focus_current_window(user, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_error_log:
        {
            const std::string text = BlobString(req_blob);
            ui->error_log(user, text.c_str());
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_render_arrow:
        {
            ui->render_arrow(user, req.f[0], req.f[1], req.u[0], req.i[0], req.f[2]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_combo:
        {
            rep.i[0] = ui->begin_combo(user, req.text, req.text2, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_combo:
        {
            ui->end_combo(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_tab_bar:
        {
            rep.i[0] = ui->begin_tab_bar(user, req.text, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_tab_bar:
        {
            ui->end_tab_bar(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_tab_item:
        {
            rep.i[0] = ui->begin_tab_item(user, req.text, req.i[0], req.i[1], req.i[2]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_tab_item:
        {
            ui->end_tab_item(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_tab_item_button:
        {
            rep.i[0] = ui->tab_item_button(user, req.text, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_table:
        {
            rep.i[0] = ui->begin_table(user, req.text, req.i[0], req.i[1], req.f[0], req.f[1], req.f[2]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_table:
        {
            ui->end_table(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_table_next_row:
        {
            ui->table_next_row(user, req.i[0], req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_table_next_column:
        {
            rep.i[0] = ui->table_next_column(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_collapsing_header:
        {
            rep.i[0] = ui->collapsing_header(user, req.text, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_next_item_open:
        {
            ui->set_next_item_open(user, req.i[0], req.i[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_selectable:
        {
            rep.i[0] = ui->selectable(user, req.text, req.i[0], req.i[1], req.f[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_small_button:
        {
            rep.i[0] = ui->small_button(user, req.text);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_arrow_button:
        {
            rep.i[0] = ui->arrow_button(user, req.text, req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_bullet:
        {
            ui->bullet(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_new_line:
        {
            ui->new_line(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_begin_group:
        {
            ui->begin_group(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_end_group:
        {
            ui->end_group(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_indent:
        {
            ui->indent(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_unindent:
        {
            ui->unindent(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_align_text_to_frame_padding:
        {
            ui->align_text_to_frame_padding(user);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_cursor_pos:
        {
            ui->set_cursor_pos(user, req.f[0], req.f[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_cursor_pos_y:
        {
            ui->set_cursor_pos_y(user, req.f[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_set_tooltip:
        {
            const std::string text = BlobString(req_blob);
            ui->set_tooltip(user, text.c_str());
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_text_disabled:
        {
            const std::string text = BlobString(req_blob);
            ui->text_disabled(user, text.c_str());
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_text_wrapped:
        {
            const std::string text = BlobString(req_blob);
            ui->text_wrapped(user, text.c_str());
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_text_link:
        {
            rep.i[0] = ui->text_link(user, req.text);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_input_text_with_hint:
        {
            const std::string initial = BlobString(req_blob);
            rep.i[0] = ui->input_text_with_hint(user, req.text, req.text2, initial.c_str(), req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_convex_poly_filled:
        {
            const uint32_t bytes = static_cast<uint32_t>(req.i[0]) * 2u * 4u;
            if (bytes <= req_blob.size())
            {
                ui->draw_convex_poly_filled(user, reinterpret_cast<const float*>(req_blob.data()), req.i[0], req.u[0], req.i[1]);
            }
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_concave_poly_filled:
        {
            const uint32_t bytes = static_cast<uint32_t>(req.i[0]) * 2u * 4u;
            if (bytes <= req_blob.size())
            {
                ui->draw_concave_poly_filled(user, reinterpret_cast<const float*>(req_blob.data()), req.i[0], req.u[0]);
            }
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_ellipse:
        {
            ui->draw_ellipse(user, req.f[0], req.f[1], req.f[2], req.f[3], req.u[0], req.f[4], req.i[0], req.f[5], req.i[1]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_ellipse_filled:
        {
            ui->draw_ellipse_filled(user, req.f[0], req.f[1], req.f[2], req.f[3], req.u[0], req.f[4], req.i[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_triangle_filled:
        {
            ui->draw_triangle_filled(user, req.f[0], req.f[1], req.f[2], req.f[3], req.f[4], req.f[5], req.u[0]);
            break;
        }
        case DISTIMGUI_BROKER_UI_OP_draw_text_font:
        {
            const std::string text = BlobString(req_blob);
            float clip_rect[4] = {req.f[4], req.f[5], req.f[6], req.f[7]};
            ui->draw_text_font(
                user, req.u64[0], req.f[0], req.f[1], req.f[2], req.u[0], text.c_str(), req.i[1], req.f[3], req.i[0] != 0 ? clip_rect : nullptr);
            break;
        }
        default:
            rep.i[0] = -1;
            break;
    }
    std::memcpy(raw, &rep, sizeof(rep));
    shm->header.type = DISTIMGUI_BROKER_MSG_UI_REPLY;
    shm->header.status = 0;
    shm->header.size = rep.data_size;
    SetEvent(req_event);
}
