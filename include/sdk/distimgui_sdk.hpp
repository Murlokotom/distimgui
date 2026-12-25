#pragma once

/**
 * Plugin-side C++ helper for isolated plugins (ADR 0018).
 *
 * Header-only, C++11, no dependency beyond host/distimgui_host.h and host/distimgui_plugin.h. It
 * wraps the function table into a Host object so a widget reads like ordinary code:
 *
 *     host.rect_filled(x0, y0, x1, y1, host.color(0.2f, 0.6f, 0.9f, 1.0f), 4.0f);
 *     host.text(x, y, 0xFFFFFFFFu, label);
 *
 * and provides a Manifest builder that produces the static JSON document describing the plugin's
 * widgets and their call formats. The plugin still owns its own heap; the Host object never frees
 * anything that belongs to the host, and the host never frees anything of the plugin's.
 */

#include "host/distimgui_host.h"
#include "host/distimgui_plugin.h"

#include <cstdio>
#include <cstring>
#include <string>

#if defined(_WIN32)
#define DISTIMGUI_PLUGIN_API __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define DISTIMGUI_PLUGIN_API __attribute__((visibility("default")))
#else
#define DISTIMGUI_PLUGIN_API
#endif

namespace distimgui
{
namespace sdk
{
class Host
{
public:
    explicit Host(const distimgui_host_services* services)
        : services_(services)
    {
    }

    bool valid() const
    {
        return services_ != nullptr && services_->struct_size >= sizeof(distimgui_host_services);
    }
    const distimgui_host_services* raw() const
    {
        return services_;
    }

    void log(int32_t level, const std::string& text) const
    {
        if (valid())
        {
            services_->log(services_->user, level, text.data(), static_cast<uint32_t>(text.size()));
        }
    }

    /* ------------------------------------------------------------------ capabilities */

    distimgui_render_caps render_caps() const
    {
        distimgui_render_caps caps;
        std::memset(&caps, 0, sizeof(caps));
        caps.struct_size = sizeof(caps);
        if (valid())
        {
            services_->get_render_caps(services_->user, &caps);
        }
        return caps;
    }

    bool supports_texture(uint32_t format) const
    {
        return (render_caps().pixel_formats & format) != 0;
    }
    std::string backend() const
    {
        distimgui_render_caps caps = render_caps();
        caps.backend[sizeof(caps.backend) - 1] = '\0';
        return std::string(caps.backend);
    }

    /* ------------------------------------------------------------------ widget host */

    bool invisible_button(const char* id, float width, float height, bool* hovered = nullptr, bool* held = nullptr, bool* clicked = nullptr) const
    {
        if (!valid())
        {
            return false;
        }
        int32_t h = 0;
        int32_t a = 0;
        int32_t c = 0;
        services_->invisible_button(services_->user, id, width, height, &h, &a, &c);
        if (hovered != nullptr)
        {
            *hovered = h != 0;
        }
        if (held != nullptr)
        {
            *held = a != 0;
        }
        if (clicked != nullptr)
        {
            *clicked = c != 0;
        }
        return c != 0;
    }

    bool item_hovered() const
    {
        return valid() && services_->is_item_hovered(services_->user) != 0;
    }
    bool item_active() const
    {
        return valid() && services_->is_item_active(services_->user) != 0;
    }
    void cursor_screen_pos(float* x, float* y) const
    {
        if (valid())
        {
            services_->get_cursor_screen_pos(services_->user, x, y);
        }
    }
    void content_region_avail(float* width, float* height) const
    {
        if (valid())
        {
            services_->get_content_region_avail(services_->user, width, height);
        }
    }
    void calc_text_size(const char* text, uint32_t len, float* width, float* height) const
    {
        if (valid())
        {
            services_->calc_text_size(services_->user, text, len, width, height);
        }
    }
    float frame_height() const
    {
        return valid() ? services_->get_frame_height(services_->user) : 0.0f;
    }
    uint32_t color_u32(const float rgba[4]) const
    {
        return valid() ? services_->color_u32(services_->user, rgba) : 0u;
    }
    uint32_t color(float r, float g, float b, float a) const
    {
        const float rgba[4] = {r, g, b, a};
        return color_u32(rgba);
    }
    void dummy(float width, float height) const
    {
        if (valid())
        {
            services_->dummy(services_->user, width, height);
        }
    }

    /* ------------------------------------------------------------------ drawing */

    void rect_filled(float x0, float y0, float x1, float y1, uint32_t col, float rounding = 0.0f) const
    {
        if (valid())
        {
            services_->draw_rect_filled(services_->user, x0, y0, x1, y1, col, rounding);
        }
    }
    void rect_filled_multi_color(
        float x0, float y0, float x1, float y1, uint32_t top_left, uint32_t top_right, uint32_t bottom_right, uint32_t bottom_left) const
    {
        if (valid())
        {
            services_->draw_rect_filled_multi_color(services_->user, x0, y0, x1, y1, top_left, top_right, bottom_right, bottom_left);
        }
    }
    void rect(float x0, float y0, float x1, float y1, uint32_t col, float rounding = 0.0f, float thickness = 1.0f) const
    {
        if (valid())
        {
            services_->draw_rect(services_->user, x0, y0, x1, y1, col, rounding, thickness);
        }
    }
    void line(float x0, float y0, float x1, float y1, uint32_t col, float thickness = 1.0f) const
    {
        if (valid())
        {
            services_->draw_line(services_->user, x0, y0, x1, y1, col, thickness);
        }
    }
    void circle_filled(float cx, float cy, float radius, uint32_t col, int32_t segments = 0) const
    {
        if (valid())
        {
            services_->draw_circle_filled(services_->user, cx, cy, radius, col, segments);
        }
    }
    void text(float x, float y, uint32_t col, const char* text_value, uint32_t len) const
    {
        if (valid() && text_value != nullptr)
        {
            services_->draw_text(services_->user, x, y, col, text_value, len);
        }
    }
    void text(float x, float y, uint32_t col, const std::string& text_value) const
    {
        text(x, y, col, text_value.data(), static_cast<uint32_t>(text_value.size()));
    }
    void path_arc_to(float cx, float cy, float radius, float a_min, float a_max, int32_t segments = 0) const
    {
        if (valid())
        {
            services_->draw_path_arc_to(services_->user, cx, cy, radius, a_min, a_max, segments);
        }
    }
    void path_stroke(uint32_t col, int32_t flags, float thickness) const
    {
        if (valid())
        {
            services_->draw_path_stroke(services_->user, col, flags, thickness);
        }
    }
    void push_clip_rect(float x0, float y0, float x1, float y1, bool intersect_with_current = true) const
    {
        if (valid())
        {
            services_->push_clip_rect(services_->user, x0, y0, x1, y1, intersect_with_current ? 1 : 0);
        }
    }
    void pop_clip_rect() const
    {
        if (valid())
        {
            services_->pop_clip_rect(services_->user);
        }
    }

    /* ------------------------------------------------------------------ textures */

    bool texture_create(const distimgui_texture_desc& desc, distimgui_texture_id* out_id) const
    {
        return valid() && services_->texture_create(services_->user, &desc, out_id) == 0;
    }
    bool texture_create_rgba(uint32_t width, uint32_t height, const void* pixels, uint32_t pixels_size, distimgui_texture_id* out_id) const
    {
        distimgui_texture_desc desc;
        std::memset(&desc, 0, sizeof(desc));
        desc.struct_size = sizeof(desc);
        desc.width = width;
        desc.height = height;
        desc.format = DISTIMGUI_TEXTURE_RGBA32;
        desc.pixels = pixels;
        desc.pixels_size = pixels_size;
        return texture_create(desc, out_id);
    }
    bool texture_update(distimgui_texture_id texture, const void* pixels, uint32_t pixels_size) const
    {
        return valid() && services_->texture_update(services_->user, texture, pixels, pixels_size) == 0;
    }
    void texture_destroy(distimgui_texture_id texture) const
    {
        if (valid())
        {
            services_->texture_destroy(services_->user, texture);
        }
    }
    void image(distimgui_texture_id texture,
               float x0,
               float y0,
               float x1,
               float y1,
               float u0 = 0.0f,
               float v0 = 0.0f,
               float u1 = 1.0f,
               float v1 = 1.0f,
               uint32_t tint_col = 0xFFFFFFFFu) const
    {
        if (valid())
        {
            services_->draw_image(services_->user, texture, x0, y0, x1, y1, u0, v0, u1, v1, tint_col);
        }
    }

private:
    const distimgui_host_services* services_;
};

/* ------------------------------------------------------------------ manifest builder */

/* Builds the JSON document a host can read without the plugin's headers. Keep the key names stable:
 * they are a public format ("distimgui.plugin/1"). */
class Manifest
{
public:
    Manifest(const char* module_id, const char* display_name, const char* version, const char* compiler)
        : module_id_(module_id != nullptr ? module_id : "")
        , display_name_(display_name != nullptr ? display_name : "")
        , version_(version != nullptr ? version : "")
        , compiler_(compiler != nullptr ? compiler : "")
        , widgets_("")
        , capabilities_("")
        , requirements_("")
        , services_min_(static_cast<int>(DISTIMGUI_HOST_SERVICES_VERSION))
        , services_max_(static_cast<int>(DISTIMGUI_HOST_SERVICES_VERSION))
    {
    }

    /* The service range the plugin accepts; defaults to the version it was compiled against. */
    Manifest& services(int min_version, int max_version)
    {
        services_min_ = min_version;
        services_max_ = max_version;
        return *this;
    }

    /* slots: comma separated kind names, e.g. "str,float,vec2,vec4". returns: "void" | "int" | "bool". */
    Manifest&
    widget(const char* module, const char* name, const char* slots, int min_args, int max_args, const char* returns, const char* description)
    {
        std::string entry = "    {\"module\": \"";
        entry += Escape(module != nullptr ? module : "");
        entry += "\", \"name\": \"";
        entry += Escape(name != nullptr ? name : "");
        entry += "\", \"slots\": [";
        entry += SlotList(slots != nullptr ? slots : "");
        entry += "], \"min_args\": ";
        entry += Number(min_args);
        entry += ", \"max_args\": ";
        entry += Number(max_args);
        entry += ", \"returns\": \"";
        entry += Escape(returns != nullptr ? returns : "void");
        entry += "\", \"description\": \"";
        entry += Escape(description != nullptr ? description : "");
        entry += "\"}";
        Append(widgets_, entry);
        return *this;
    }

    Manifest& capability(const char* key, const char* value)
    {
        Append(capabilities_, Pair(key, value));
        return *this;
    }

    /* What the plugin needs from the host, e.g. requirement("texture_format", "RGBA32"). */
    Manifest& requirement(const char* key, const char* value)
    {
        Append(requirements_, Pair(key, value));
        return *this;
    }

    std::string json() const
    {
        std::string out = "{\n  \"schema\": \"distimgui.plugin/1\",\n  \"module_id\": \"";
        out += Escape(module_id_);
        out += "\",\n  \"display_name\": \"";
        out += Escape(display_name_);
        out += "\",\n  \"version\": \"";
        out += Escape(version_);
        out += "\",\n  \"compiler\": \"";
        out += Escape(compiler_);
        out += "\",\n  \"isolation\": \"c-abi\",\n  \"services\": {\"min\": ";
        out += Number(services_min_);
        out += ", \"max\": ";
        out += Number(services_max_);
        out += "},\n  \"capabilities\": {";
        out += capabilities_;
        out += "},\n  \"requirements\": {";
        out += requirements_;
        out += "},\n  \"widgets\": [\n";
        out += widgets_;
        out += "\n  ]\n}\n";
        return out;
    }

private:
    static std::string Number(int value)
    {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%d", value);
        return std::string(buffer);
    }

    static std::string Escape(const std::string& text)
    {
        std::string out;
        out.reserve(text.size() + 8);
        for (size_t i = 0; i < text.size(); i++)
        {
            const char c = text[i];
            switch (c)
            {
                case '\"':
                    out += "\\\"";
                    break;
                case '\\':
                    out += "\\\\";
                    break;
                case '\n':
                    out += "\\n";
                    break;
                case '\r':
                    out += "\\r";
                    break;
                case '\t':
                    out += "\\t";
                    break;
                default:
                    if (static_cast<unsigned char>(c) < 0x20)
                    {
                        char buffer[8];
                        std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned char>(c));
                        out += buffer;
                    }
                    else
                    {
                        out += c;
                    }
                    break;
            }
        }
        return out;
    }

    static std::string SlotList(const std::string& slots)
    {
        std::string out;
        size_t start = 0;
        while (start <= slots.size())
        {
            const size_t comma = slots.find(',', start);
            std::string item = slots.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
            const size_t first = item.find_first_not_of(" \t");
            const size_t last = item.find_last_not_of(" \t");
            if (first != std::string::npos)
            {
                if (!out.empty())
                {
                    out += ", ";
                }
                out += "\"" + Escape(item.substr(first, last - first + 1)) + "\"";
            }
            if (comma == std::string::npos)
            {
                break;
            }
            start = comma + 1;
        }
        return out;
    }

    static std::string Pair(const char* key, const char* value)
    {
        std::string out;
        if (key == nullptr)
        {
            return out;
        }
        out = "\"";
        out += Escape(key);
        out += "\": \"";
        out += Escape(value != nullptr ? value : "");
        out += "\"";
        return out;
    }

    static void Append(std::string& list, const std::string& item)
    {
        if (!list.empty())
        {
            list += ", ";
        }
        list += item;
    }

    std::string module_id_;
    std::string display_name_;
    std::string version_;
    std::string compiler_;
    std::string widgets_;
    std::string capabilities_;
    std::string requirements_;
    int services_min_;
    int services_max_;
};
}  // namespace sdk
}  // namespace distimgui
