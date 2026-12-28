#pragma once

/**
 * UI tunnel for isolated widget plugins that run third-party Dear ImGui widgets (services version 5).
 *
 * A plugin that wraps a widget library written against Dear ImGui (for example ImGuiColorTextEdit)
 * cannot call the host's Dear ImGui symbols: it imports nothing from the host. Instead this table
 * lets the plugin execute the Dear ImGui operations the widget uses on the host's context. The
 * plugin compiles the unmodified widget sources against the Dear ImGui headers for types and enums,
 * and its own adapter implements the subset of the ImGui:: API used by the widget in terms of these
 * calls. No Dear ImGui source is compiled into the plugin.
 *
 * Every call runs on the host's current Dear ImGui context and current window, inside the host's
 * frame (between ImGui::NewFrame and ImGui::Render). Pointers passed in (text, buffers, callback)
 * are only valid for the call. Clip rects and draw primitives go to the current host window's draw
 * list.
 *
 * Added in host services version 5: `distimgui_host_services::ui` points to this table.
 * Version 6 appends window, table-sorting, key, splitter and font-range operations used by
 * ImGuiFileDialog; all earlier fields keep their positions.
 *
 * `get_frame_state` writes only the prefix covered by the caller's `struct_size` field, so plugins
 * built against an older frame-state layout stay binary-compatible.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define DISTIMGUI_UI_TUNNEL_VERSION 6u

    /* RGBA colour passed by value through the UI tunnel (ColorPicker4). */
    typedef struct distimgui_color_rgba
    {
        float r;
        float g;
        float b;
        float a;
    } distimgui_color_rgba;

    /* Value-based results for input widgets added in UI tunnel version 3. */
    typedef struct distimgui_int_result
    {
        int32_t value;
        int32_t changed;
    } distimgui_int_result;

    typedef struct distimgui_float_result
    {
        float value;
        int32_t changed;
    } distimgui_float_result;

    typedef struct distimgui_float4_result
    {
        float value[4];
        int32_t changed;
    } distimgui_float4_result;

    typedef struct distimgui_text_size
    {
        float width;
        float height;
        int32_t remaining_offset; /* offset into the measured text, -1 when out_remaining was null */
    } distimgui_text_size;

    typedef struct distimgui_vec2_result
    {
        float x;
        float y;
    } distimgui_vec2_result;

    typedef struct distimgui_table_sort_spec
    {
        uint32_t column_user_id;
        int32_t column_index;
        int32_t sort_order;
        int32_t sort_direction;
    } distimgui_table_sort_spec;

    /* Sort specs of the current host table, added in UI tunnel version 6. */
    typedef struct distimgui_table_sort_specs
    {
        int32_t specs_count;
        int32_t specs_dirty;
        distimgui_table_sort_spec specs[8];
    } distimgui_table_sort_specs;

    /* Mirror of the host's current frame state that Dear ImGui widgets read directly from ImGuiIO,
     * ImGuiStyle, ImFont, ImGuiWindow and ImGuiContext. Filled by get_frame_state(). */
    typedef struct distimgui_ui_frame_state
    {
        uint32_t struct_size;
        /* ImGuiIO */
        int32_t config_input_text_cursor_blink;
        int32_t config_macosx_behaviors;
        float delta_time;
        float mouse_double_click_time;
        int32_t want_capture_mouse;
        /* ImGuiStyle fields read by widgets */
        float style_alpha;
        float style_child_border_size;
        float style_font_scale_dpi;
        float style_input_text_cursor_size;
        float style_item_spacing[2];
        float style_window_padding[2];
        float style_frame_padding[2];
        float style_scrollbar_size;
        /* font and metrics */
        float font_size;
        float text_line_height;
        float text_line_height_with_spacing;
        float frame_height;
        float frame_height_with_spacing;
        uint32_t ellipsis_char;
        /* current window */
        float window_inner_min[2];
        float window_inner_max[2];
        int32_t window_scrollbar_x;
        int32_t window_scrollbar_y;
        uint32_t viewport_id;
        int32_t nav_cursor_visible;
        /* current draw list clip rect */
        float clip_rect[4];
        /* UTF-8 characters queued this frame (io.InputQueueCharacters) */
        uint32_t text_length;
        char text[256];
        /* added in UI tunnel version 2 */
        float mouse_pos[2];
        float mouse_delta[2];
        float mouse_wheel;
        int32_t mouse_clicked[3];
        int32_t mouse_released[3];
        float mouse_clicked_pos[3][2];
        int32_t want_text_input;
        uint32_t window_id;
        uint32_t hovered_window_id;
        float window_pos[2];
        float window_size[2];
        /* added in UI tunnel version 4 */
        uint32_t config_flags;
        uint32_t backend_flags;
        int32_t key_shift;
        float window_deco_inner_y1;
        float window_deco_outer_y1;
        float window_scroll[2];
        float window_scroll_max[2];
        float window_work_rect[4];
        uint32_t active_id;
        /* added in UI tunnel version 6 */
        float cursor_screen_pos[2];
        float cursor_pos[2];
        float content_region_rect[4];
        uint32_t last_active_id;
        uint32_t nav_id;
        int32_t key_ctrl;
        int32_t key_alt;
        int32_t key_super;
        int32_t config_viewports_no_decoration;
    } distimgui_ui_frame_state;

    typedef struct distimgui_ui_tunnel
    {
        uint32_t struct_size;
        uint32_t version;

        /* --- frame state --- */
        void (*get_frame_state)(void* user, distimgui_ui_frame_state* out);
        /* Called after the widget ran: applies io.WantCaptureMouse back to the host. */
        void (*set_want_capture_mouse)(void* user, int32_t want);

        /* --- child windows, popups, tooltips, disabled blocks --- */
        int32_t (*begin_child)(void* user, const char* title, float width, float height, int32_t child_flags, int32_t window_flags);
        void (*end_child)(void* user);
        void (*begin_disabled)(void* user, int32_t disabled);
        void (*end_disabled)(void* user);
        int32_t (*begin_popup)(void* user, const char* id, int32_t flags);
        void (*end_popup)(void* user);
        int32_t (*begin_tooltip)(void* user);
        void (*end_tooltip)(void* user);
        void (*close_current_popup)(void* user);
        void (*open_popup)(void* user, const char* id, int32_t flags);
        int32_t (*is_popup_open)(void* user, const char* id, int32_t flags);

        /* --- widgets --- */
        int32_t (*button)(void* user, const char* label, float width, float height);
        int32_t (*invisible_button)(void* user, const char* label, float width, float height, int32_t flags);
        /* Version 3: the host owns the edit buffer. Runs InputText with initial_text and returns the
         * ImGui result; the edited text is read back with input_text_result. */
        int32_t (*input_text)(void* user, const char* label, const char* initial_text, int32_t flags);
        /* Returns a host-owned UTF-8 pointer (valid until the next UI call) and its length. */
        const char* (*input_text_result)(void* user, uint32_t* out_length);
        void (*input_text_clear)(void* user);
        void (*text_unformatted)(void* user, const char* text, const char* text_end);

        /* --- layout and window setup --- */
        void (*same_line)(void* user, float offset_from_start_x, float spacing);
        void (*set_next_item_width)(void* user, float width);
        void (*set_next_window_content_size)(void* user, float width, float height);
        void (*set_next_window_pos)(void* user, float x, float y, int32_t cond, float pivot_x, float pivot_y);
        void (*set_next_window_size)(void* user, float width, float height, int32_t cond);
        void (*set_next_window_focus)(void* user);
        void (*set_next_window_bg_alpha)(void* user, float alpha);
        void (*set_scroll_here_y)(void* user, float center_y_ratio);
        void (*set_scroll_x)(void* user, float value);
        void (*set_scroll_y)(void* user, float value);
        void (*set_cursor_screen_pos)(void* user, float x, float y);
        void (*set_keyboard_focus_here)(void* user, int32_t offset);
        void (*set_window_focus)(void* user, const char* name);
        void (*set_mouse_cursor)(void* user, int32_t cursor);
        void (*set_next_frame_want_capture_keyboard)(void* user, int32_t want);
        void (*bring_current_window_to_front)(void* user);

        /* --- queries --- */
        void (*get_content_region_avail)(void* user, float* width, float* height);
        void (*get_cursor_screen_pos)(void* user, float* x, float* y);
        float (*get_scroll_x)(void* user);
        float (*get_scroll_y)(void* user);
        float (*get_scroll_max_y)(void* user);
        void (*get_window_pos)(void* user, float* x, float* y);
        void (*get_window_size)(void* user, float* width, float* height);
        float (*get_window_width)(void* user);
        float (*get_frame_height)(void* user);
        float (*get_frame_height_with_spacing)(void* user);
        float (*get_text_line_height_with_spacing)(void* user);
        float (*get_font_size)(void* user);
        double (*get_time)(void* user);
        void (*get_window_scrollbar_rect)(void* user, int32_t axis, float* x0, float* y0, float* x1, float* y1);
        void (*calc_text_size)(
            void* user, const char* text, const char* text_end, int32_t hide_text_after_double_hash, float wrap_width, float* width, float* height);
        uint32_t (*get_color_u32_idx)(void* user, int32_t idx, float alpha_mul);
        uint32_t (*get_color_u32_col)(void* user, uint32_t col, float alpha_mul);
        void (*push_style_color_vec4)(void* user, int32_t idx, float r, float g, float b, float a);
        void (*push_style_color_u32)(void* user, int32_t idx, uint32_t col);
        void (*pop_style_color)(void* user, int32_t count);
        void (*push_style_var_vec2)(void* user, int32_t idx, float x, float y);
        void (*pop_style_var)(void* user, int32_t count);
        void (*push_id)(void* user, int32_t id);
        void (*pop_id)(void* user);

        /* --- input queries --- */
        int32_t (*is_item_clicked)(void* user, int32_t button);
        int32_t (*is_item_deactivated)(void* user);
        int32_t (*is_item_visible)(void* user);
        int32_t (*is_window_appearing)(void* user);
        int32_t (*is_window_focused)(void* user, int32_t flags);
        int32_t (*is_window_hovered)(void* user, int32_t flags);
        int32_t (*is_mouse_clicked)(void* user, int32_t button, int32_t repeat);
        int32_t (*is_mouse_double_clicked)(void* user, int32_t button);
        int32_t (*is_mouse_down)(void* user, int32_t button);
        int32_t (*is_mouse_released)(void* user, int32_t button);
        int32_t (*is_mouse_dragging)(void* user, int32_t button, float lock_threshold);
        void (*get_mouse_drag_delta)(void* user, int32_t button, float lock_threshold, float* dx, float* dy);
        void (*reset_mouse_drag_delta)(void* user, int32_t button);
        int32_t (*is_mouse_hovering_rect)(void* user, float x0, float y0, float x1, float y1, int32_t clip);
        void (*get_mouse_pos)(void* user, float* x, float* y);
        int32_t (*is_key_down)(void* user, int32_t key);
        int32_t (*is_key_pressed)(void* user, int32_t key, int32_t repeat);
        int32_t (*is_key_chord_pressed)(void* user, int32_t key_chord);
        int32_t (*shortcut)(void* user, int32_t key_chord, int32_t flags);

        /* --- draw list of the current host window --- */
        void (*draw_rect_filled)(void* user, float x0, float y0, float x1, float y1, uint32_t col, float rounding, int32_t flags);
        void (*draw_rect)(void* user, float x0, float y0, float x1, float y1, uint32_t col, float rounding, float thickness, int32_t flags);
        void (*draw_line)(void* user, float x0, float y0, float x1, float y1, uint32_t col, float thickness, int32_t flags);
        void (*draw_circle)(void* user, float cx, float cy, float radius, uint32_t col, int32_t segments, float thickness);
        void (*draw_circle_filled)(void* user, float cx, float cy, float radius, uint32_t col, int32_t segments);
        void (*draw_triangle)(void* user, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t col, float thickness, int32_t flags);
        void (*draw_text)(void* user, float x, float y, uint32_t col, const char* text, const char* text_end);
        void (*draw_glyph)(void* user, float x, float y, float font_size, uint32_t col, uint32_t codepoint);
        void (*push_clip_rect)(void* user, float x0, float y0, float x1, float y1, int32_t intersect_with_current);
        void (*pop_clip_rect)(void* user);

        /* --- added in UI tunnel version 2: more windows, menus, widgets, fonts, style, paths --- */
        int32_t (*begin_window)(void* user, const char* name, int32_t flags);
        void (*end_window)(void* user);
        int32_t (*begin_popup_modal)(void* user, const char* name, void* p_open, int32_t flags);
        int32_t (*begin_menu)(void* user, const char* label);
        void (*end_menu)(void* user);
        /* Version 3: value based. Returns bit 0 = clicked, bit 1 = selected after the call. */
        int32_t (*menu_item)(void* user, const char* label, const char* shortcut, int32_t selected, int32_t enabled);
        void (*separator)(void* user);
        void (*spacing)(void* user);
        void (*dummy)(void* user, float width, float height);
        void (*set_cursor_pos_x)(void* user, float local_x);
        void (*set_item_default_focus)(void* user);
        int32_t (*is_item_hovered)(void* user, int32_t flags);
        int32_t (*is_item_focused)(void* user);
        int32_t (*is_any_item_active)(void* user);
        uint32_t (*get_hovered_id)(void* user);
        uint32_t (*get_id)(void* user, const char* str);
        void (*set_focus_id)(void* user, uint32_t id);
        void (*set_key_owner)(void* user, int32_t key, uint32_t owner_id, int32_t flags);
        /* Version 3: value based; returns the edited colour by value. */
        distimgui_color_rgba (*color_picker4)(
            void* user, const char* label, distimgui_color_rgba col, int32_t flags, distimgui_color_rgba ref_col, int32_t has_ref);
        void (*image)(void* user, uint64_t texture_id, float width, float height, float u0, float v0, float u1, float v1);
        int32_t (*image_button)(void* user,
                                const char* label,
                                uint64_t texture_id,
                                float width,
                                float height,
                                float u0,
                                float v0,
                                float u1,
                                float v1,
                                const float bg_col[4],
                                const float tint_col[4]);
        void (*push_font)(void* user, float font_size);
        void (*pop_font)(void* user);
        /* Version 3: registers font bytes in the host atlas (the host copies them) and returns an
         * opaque font id; 0 on failure. push_font_id(0, size) keeps the host's current font. */
        uint64_t (*font_add_from_memory)(void* user, const void* data, uint32_t size, float size_pixels, const char* name);
        void (*push_font_id)(void* user, uint64_t font_id, float font_size);
        /* Copies the host ImGuiStyle into out_style (up to size bytes). */
        void (*get_style)(void* user, void* out_style, uint32_t size);
        /* xy is an array of count pairs (x, y). */
        void (*draw_polyline)(void* user, const float* xy, int32_t count, uint32_t col, float thickness, int32_t flags);
        void (*draw_channels_split)(void* user, int32_t count);
        void (*draw_channels_set_current)(void* user, int32_t channel);
        void (*draw_channels_merge)(void* user);

        /* --- added in UI tunnel version 3: value-based standard input widgets --- */
        distimgui_int_result (*checkbox)(void* user, const char* label, int32_t value);
        distimgui_float_result (*input_float)(
            void* user, const char* label, float value, float step, float step_fast, const char* format, int32_t flags);
        distimgui_int_result (*input_int)(void* user, const char* label, int32_t value, int32_t step, int32_t step_fast, int32_t flags);
        distimgui_int_result (*drag_int)(
            void* user, const char* label, int32_t value, float speed, int32_t min_value, int32_t max_value, const char* format, int32_t flags);
        distimgui_float4_result (*drag_float_n)(void* user,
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
                                                int32_t flags);

        /* --- added in UI tunnel version 4: rich markdown widgets, fonts, state storage, paths --- */
        distimgui_color_rgba (*get_style_color_vec4)(void* user, int32_t idx);
        float (*get_font_baked_ascent)(void* user);
        uint64_t (*get_font_atlas_texture)(void* user);
        distimgui_text_size (*font_calc_text_size)(
            void* user, uint64_t font_id, float size, float max_width, float wrap_width, const char* text, int32_t text_length);
        int32_t (*font_calc_word_wrap_position)(void* user, uint64_t font_id, float size, const char* text, int32_t text_length, float wrap_width);
        int32_t (*state_get_int)(void* user, uint32_t key, int32_t default_value);
        void (*state_set_int)(void* user, uint32_t key, int32_t value);
        int32_t (*state_get_bool)(void* user, uint32_t key, int32_t default_value);
        void (*state_set_bool)(void* user, uint32_t key, int32_t value);
        float (*state_get_float)(void* user, uint32_t key, float default_value);
        void (*state_set_float)(void* user, uint32_t key, float value);
        void (*get_cursor_pos)(void* user, float* x, float* y);
        float (*get_cursor_pos_x)(void* user);
        float (*get_cursor_pos_y)(void* user);
        void (*get_item_rect_min)(void* user, float* x, float* y);
        void (*get_item_rect_max)(void* user, float* x, float* y);
        void (*get_item_rect_size)(void* user, float* width, float* height);
        uint32_t (*get_item_id)(void* user);
        int32_t (*get_frame_count)(void* user);
        int32_t (*get_mouse_clicked_count)(void* user, int32_t button);
        int32_t (*is_any_item_hovered)(void* user);
        int32_t (*is_item_active)(void* user);
        int32_t (*is_mouse_pos_valid)(void* user, float x, float y);
        int32_t (*is_rect_visible)(void* user, float x0, float y0, float x1, float y1);
        int32_t (*is_mouse_drag_past_threshold)(void* user, int32_t button, float threshold);
        int32_t (*is_key_chord_pressed_ex)(void* user, int32_t key_chord, int32_t flags, uint32_t owner_id);
        float (*get_text_line_height)(void* user);
        float (*get_window_height)(void* user);
        /* returns bit 0 pressed, bit 1 hovered, bit 2 held */
        int32_t (*button_behavior)(void* user, float x0, float y0, float x1, float y1, uint32_t id, int32_t flags);
        int32_t (*item_add)(void* user, float x0, float y0, float x1, float y1, uint32_t id, int32_t extra_flags);
        void (*set_active_id)(void* user, uint32_t id);
        void (*clear_active_id)(void* user);
        void (*keep_alive_id)(void* user, uint32_t id);
        void (*focus_current_window)(void* user, int32_t flags);
        void (*error_log)(void* user, const char* text);
        void (*render_arrow)(void* user, float x, float y, uint32_t col, int32_t dir, float scale);
        int32_t (*begin_combo)(void* user, const char* label, const char* preview, int32_t flags);
        void (*end_combo)(void* user);
        int32_t (*begin_tab_bar)(void* user, const char* str_id, int32_t flags);
        void (*end_tab_bar)(void* user);
        /* returns bit 0 open, bit 1 p_open value after the call */
        int32_t (*begin_tab_item)(void* user, const char* label, int32_t p_open_value, int32_t has_p_open, int32_t flags);
        void (*end_tab_item)(void* user);
        int32_t (*tab_item_button)(void* user, const char* label, int32_t flags);
        int32_t (*begin_table)(void* user, const char* str_id, int32_t columns, int32_t flags, float outer_w, float outer_h, float inner_width);
        void (*end_table)(void* user);
        void (*table_next_row)(void* user, int32_t flags, float min_row_height);
        int32_t (*table_next_column)(void* user);
        int32_t (*collapsing_header)(void* user, const char* label, int32_t flags);
        void (*set_next_item_open)(void* user, int32_t is_open, int32_t cond);
        int32_t (*selectable)(void* user, const char* label, int32_t selected, int32_t flags, float width, float height);
        int32_t (*small_button)(void* user, const char* label);
        int32_t (*arrow_button)(void* user, const char* str_id, int32_t dir);
        void (*bullet)(void* user);
        void (*new_line)(void* user);
        void (*begin_group)(void* user);
        void (*end_group)(void* user);
        void (*indent)(void* user, float width);
        void (*unindent)(void* user, float width);
        void (*align_text_to_frame_padding)(void* user);
        void (*set_cursor_pos)(void* user, float x, float y);
        void (*set_cursor_pos_y)(void* user, float y);
        void (*set_tooltip)(void* user, const char* text);
        void (*text_disabled)(void* user, const char* text);
        void (*text_wrapped)(void* user, const char* text);
        int32_t (*text_link)(void* user, const char* label);
        int32_t (*input_text_with_hint)(void* user, const char* label, const char* hint, const char* initial_text, int32_t flags);
        void (*draw_convex_poly_filled)(void* user, const float* xy, int32_t count, uint32_t col, int32_t flags);
        void (*draw_concave_poly_filled)(void* user, const float* xy, int32_t count, uint32_t col);
        void (*draw_ellipse)(
            void* user, float cx, float cy, float rx, float ry, uint32_t col, float rot, int32_t segments, float thickness, int32_t flags);
        void (*draw_ellipse_filled)(void* user, float cx, float cy, float rx, float ry, uint32_t col, float rot, int32_t segments);
        void (*draw_triangle_filled)(void* user, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t col);
        void (*draw_text_font)(void* user,
                               uint64_t font_id,
                               float size,
                               float x,
                               float y,
                               uint32_t col,
                               const char* text,
                               int32_t text_length,
                               float wrap_width,
                               const float* clip_rect);

        /* --- added in UI tunnel version 5: Lua-friendly widgets, menus and table setup --- */
        void (*push_id_str)(void* user, const char* str);
        distimgui_float_result (*slider_float)(
            void* user, const char* label, float value, float min_value, float max_value, const char* format, int32_t flags);
        distimgui_int_result (*slider_int)(
            void* user, const char* label, int32_t value, int32_t min_value, int32_t max_value, const char* format, int32_t flags);
        distimgui_float4_result (*slider_float_n)(void* user,
                                                  const char* label,
                                                  int32_t components,
                                                  float v0,
                                                  float v1,
                                                  float v2,
                                                  float v3,
                                                  float min_value,
                                                  float max_value,
                                                  const char* format,
                                                  int32_t flags);
        distimgui_float4_result (*input_float_n)(void* user,
                                                 const char* label,
                                                 int32_t components,
                                                 float v0,
                                                 float v1,
                                                 float v2,
                                                 float v3,
                                                 float step,
                                                 float step_fast,
                                                 const char* format,
                                                 int32_t flags);
        void (*progress_bar)(void* user, float fraction, float width, float height, const char* overlay);
        int32_t (*radio_button)(void* user, const char* label, int32_t active);
        int32_t (*tree_node_ex)(void* user, const char* label, int32_t flags);
        void (*tree_pop)(void* user);
        int32_t (*begin_main_menu_bar)(void* user);
        void (*end_main_menu_bar)(void* user);
        int32_t (*begin_menu_bar)(void* user);
        void (*end_menu_bar)(void* user);
        void (*separator_text)(void* user, const char* label);
        void (*push_style_var_float)(void* user, int32_t idx, float val);
        void (*push_style_var_x)(void* user, int32_t idx, float val_x);
        void (*push_style_var_y)(void* user, int32_t idx, float val_y);
        int32_t (*input_text_multiline)(void* user, const char* label, const char* initial_text, float width, float height, int32_t flags);
        distimgui_color_rgba (*color_edit4)(void* user, const char* label, distimgui_color_rgba col, int32_t flags);
        distimgui_color_rgba (*color_edit3)(void* user, const char* label, distimgui_color_rgba col, int32_t flags);
        int32_t (*begin_list_box)(void* user, const char* label, float width, float height);
        void (*end_list_box)(void* user);
        void (*table_setup_column)(void* user, const char* label, int32_t flags, float init_width_or_weight, uint32_t user_id);
        void (*table_headers_row)(void* user);
        void (*table_header)(void* user, const char* label);
        int32_t (*table_get_column_count)(void* user);
        int32_t (*table_get_column_index)(void* user);
        int32_t (*table_get_row_index)(void* user);
        int32_t (*table_get_column_flags)(void* user, int32_t column_n);
        void (*table_set_column_enabled)(void* user, int32_t column_n, int32_t v);
        void (*table_setup_scroll_freeze)(void* user, int32_t cols, int32_t rows);
        void (*table_set_bg_color)(void* user, int32_t target, uint32_t color, int32_t column_n);
        void (*table_angled_headers_row)(void* user);
        void (*set_next_item_allow_overlap)(void* user);
        void (*set_next_window_collapsed)(void* user, int32_t collapsed, int32_t cond);
        int32_t (*table_set_column_index)(void* user, int32_t column_n);
        const char* (*table_get_column_name)(void* user, int32_t column_n);
        void (*push_item_width)(void* user, float item_width);
        void (*pop_item_width)(void* user);
        float (*calc_item_width)(void* user);
        void (*push_text_wrap_pos)(void* user, float wrap_local_pos_x);
        void (*pop_text_wrap_pos)(void* user);
        void (*set_scroll_from_pos_x)(void* user, float local_x, float center_x_ratio);
        void (*set_scroll_from_pos_y)(void* user, float local_y, float center_y_ratio);
        void (*set_next_window_scroll)(void* user, float scroll_x, float scroll_y);
        int32_t (*is_item_edited)(void* user);
        int32_t (*is_item_activated)(void* user);
        int32_t (*is_item_deactivated_after_edit)(void* user);
        int32_t (*get_key_pressed_amount)(void* user, int32_t key, float repeat_delay, float repeat_rate);
        const char* (*get_style_color_name)(void* user, int32_t idx);
        void (*plot_lines)(void* user,
                           const char* label,
                           const float* values,
                           int32_t values_count,
                           int32_t values_offset,
                           const char* overlay_text,
                           float scale_min,
                           float scale_max,
                           float graph_size_x,
                           float graph_size_y);
        void (*plot_histogram)(void* user,
                               const char* label,
                               const float* values,
                               int32_t values_count,
                               int32_t values_offset,
                               const char* overlay_text,
                               float scale_min,
                               float scale_max,
                               float graph_size_x,
                               float graph_size_y);

        /* --- added in UI tunnel version 6: ImGuiFileDialog support --- */
        uint32_t (*get_active_id)(void* user);
        int32_t (*is_key_released)(void* user, int32_t key);
        void (*push_id_ptr)(void* user, uint64_t ptr);
        void (*set_window_pos)(void* user, float x, float y, int32_t cond);
        void (*set_next_window_size_constraints)(void* user, float min_x, float min_y, float max_x, float max_y);
        void (*set_next_window_class)(void* user,
                                      uint32_t viewport_flags_override_set,
                                      uint32_t viewport_flags_override_clear,
                                      uint32_t class_id,
                                      uint32_t parent_viewport_id,
                                      uint32_t parent_window_id);
        void (*separator_ex)(void* user, int32_t flags, float thickness);
        distimgui_vec2_result (*calc_item_size)(void* user, float size_x, float size_y, float default_w, float default_h);
        int32_t (*begin_table_ex)(
            void* user, const char* str_id, uint32_t id, int32_t columns, int32_t flags, float outer_w, float outer_h, float inner_width);
        void (*table_get_sort_specs)(void* user, distimgui_table_sort_specs* out);
        void (*table_set_sort_specs_dirty)(void* user, int32_t dirty);
        int32_t (*table_get_hovered_column)(void* user);
        int32_t (*table_get_hovered_row)(void* user);
        int32_t (*splitter_behavior)(void* user,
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
                                     uint32_t bg_col);
        /* Registers a font with explicit Unicode ranges (pairs of inclusive code points, range_count pairs). */
        uint64_t (*font_add_from_memory_glyphs)(
            void* user, const void* data, uint32_t size, float size_pixels, const char* name, const uint32_t* range_pairs, uint32_t range_count);
    } distimgui_ui_tunnel;

    /* The single UI tunnel table. Valid for the lifetime of the process. */
    const distimgui_ui_tunnel* distimgui_host_ui_tunnel(void);

#ifdef __cplusplus
}
#endif
