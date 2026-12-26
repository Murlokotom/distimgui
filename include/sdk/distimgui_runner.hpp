#pragma once

/**
 * Header-only application runner for distimgui (SDK helper, C++11).
 *
 * Similar in spirit to HelloImGui::Runner: it owns the Dear ImGui context, the display/window, the
 * font rasterizer selection, the visual backend selection, dynamically loaded isolated plugins and
 * screenshot capture. Use Run() for a one-call application, or BeginFrame()/EndFrame() for manual
 * frame control (for example inside another engine loop).
 *
 *   distimgui::RunnerParams params;
 *   params.window.title = "my app";
 *   params.show_gui = [] { ImGui::Text("hello"); };
 *   return distimgui::Run(params);
 *
 * Runtime switching (backend, font rasterizer) is queued and applied safely after the current
 * frame has been presented; plugins can be loaded and unloaded at any time between frames.
 */

#include "imgui.h"

#include "dist/distimgui_backend.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_fonts.h"
#include "dist/distimgui_module.h"
#include "host/distimgui_host_services.h"
#include "host/distimgui_plugin.h"
#include "loader/distimgui_loader.h"
#include "renderer/distimgui_renderer_caps.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace distimgui
{
typedef std::function<void()> VoidFunction;

struct WindowParams
{
    std::string title = "distimgui";
    int width = 1280;
    int height = 720;
    bool visible = true;
    bool viewports = false;
    bool docking = false;
    bool fullscreen = false;
};

struct RunnerParams
{
    WindowParams window;
    /* Backend name such as "OPENGL3_GLFW" or "DX11_WIN32"; empty keeps the first registered one. */
    std::string backend;
    /* Font rasterizer name such as "stb_truetype" or "freetype"; empty keeps the default. */
    std::string font_driver;
    /* Empty: no imgui.ini is written. */
    std::string ini_filename;
    /* Optional: called once after the context and font rasterizer exist, before the first frame.
     * Add custom fonts here (the default font is already added). */
    VoidFunction setup_fonts;
    /* Called every frame between ImGui::NewFrame() and ImGui::Render(). */
    VoidFunction show_gui;
};

class Runner
{
public:
    Runner() = default;
    explicit Runner(const RunnerParams& params)
        : params_(params)
    {
    }
    ~Runner()
    {
        Shutdown();
    }

    Runner(const Runner&) = delete;
    Runner& operator=(const Runner&) = delete;

    const RunnerParams& Params() const
    {
        return params_;
    }
    RunnerParams& Params()
    {
        return params_;
    }
    bool Initialized() const
    {
        return initialized_;
    }
    bool IsRunning() const
    {
        return running_;
    }
    distimgui_display* Display() const
    {
        return display_;
    }
    const std::string& Error() const
    {
        return error_;
    }

    /* Creates the ImGui context, selects the font rasterizer, sets host services caps, selects the
     * backend and creates the window/display. Idempotent. */
    bool Initialize()
    {
        if (initialized_)
        {
            return true;
        }
        error_.clear();
        stop_requested_ = false;

        if (ImGui::GetCurrentContext() == nullptr)
        {
            ImGui::CreateContext();
            owns_context_ = true;
        }
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = params_.ini_filename.empty() ? nullptr : params_.ini_filename.c_str();
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        if (params_.window.docking)
        {
            io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        }

        if (!params_.font_driver.empty() && distimgui_fonts_select(params_.font_driver.c_str()) != 0)
        {
            error_ = "font rasterizer '" + params_.font_driver + "' is not registered";
            return false;
        }
        if (distimgui_fonts_apply() != 0)
        {
            error_ = "font rasterizer failed to install (registered: " + std::to_string(distimgui_fonts_count()) + ")";
            return false;
        }
        if (io.Fonts != nullptr)
        {
            io.Fonts->AddFontDefault();
        }
        if (params_.setup_fonts)
        {
            params_.setup_fonts();
        }

        distimgui_render_caps caps = {};
        if (distimgui_renderer_caps(&caps) != 0)
        {
            caps.struct_size = sizeof(caps);
            std::snprintf(caps.backend, sizeof(caps.backend), "%s", "distimgui");
            caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
            caps.max_texture_size = 16384u;
            caps.native_texture_kind = DISTIMGUI_NATIVE_TEXTURE_NONE;
            caps.flags = DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES;
        }
        distimgui_host_services_set_render_caps(&caps);

        if (distimgui_backend_count() <= 0)
        {
            error_ = "no visual backend is registered";
            return false;
        }
        if (!params_.backend.empty() && distimgui_backend_select(params_.backend.c_str()) != 0)
        {
            error_ = "visual backend '" + params_.backend + "' is not registered";
            return false;
        }
        if (!CreateDisplay(error_))
        {
            return false;
        }
        if (params_.window.fullscreen && distimgui_display_set_fullscreen(display_, 1) != 0)
        {
            error_ = "cannot enter fullscreen";
            return false;
        }
        initialized_ = true;
        return true;
    }

    /* One-call application loop: Initialize(), frames until the window closes or Stop(), Shutdown(). */
    int Run()
    {
        if (!Initialize())
        {
            return 1;
        }
        while (!stop_requested_ && BeginFrame())
        {
            if (params_.show_gui)
            {
                params_.show_gui();
            }
            EndFrame();
        }
        Shutdown();
        return error_.empty() ? 0 : 1;
    }

    /* Manual frame control: BeginFrame pumps events, starts a new Dear ImGui frame. */
    bool BeginFrame()
    {
        if (!initialized_ && !Initialize())
        {
            return false;
        }
        if (display_ == nullptr)
        {
            return false;
        }
        if (distimgui_display_new_frame(display_) != 0)
        {
            running_ = false;
            return false;
        }
        ImGui::NewFrame();
        running_ = true;
        return true;
    }

    /* Manual frame control: renders, presents, polls host textures and applies queued switches. */
    void EndFrame()
    {
        if (!running_ || display_ == nullptr)
        {
            return;
        }
        ImGui::Render();
        distimgui_display_present(display_);
        distimgui_host_services_poll();
        running_ = false;

        if (!pending_font_driver_.empty())
        {
            const std::string name = pending_font_driver_;
            pending_font_driver_.clear();
            if (distimgui_fonts_select(name.c_str()) != 0 || distimgui_fonts_apply() != 0)
            {
                error_ = "cannot switch font rasterizer to '" + name + "'";
            }
            else
            {
                error_.clear();
            }
        }
        if (!pending_backend_.empty())
        {
            const std::string requested = pending_backend_;
            pending_backend_.clear();
            ApplyBackend(requested);
        }
        if (pending_fullscreen_ >= 0)
        {
            const int value = pending_fullscreen_;
            pending_fullscreen_ = -1;
            if (display_ != nullptr && distimgui_display_set_fullscreen(display_, value) != 0)
            {
                error_ = value != 0 ? "cannot switch to fullscreen" : "cannot switch to windowed mode";
            }
            else
            {
                error_.clear();
            }
        }
    }

    void Stop()
    {
        stop_requested_ = true;
    }

    void Shutdown()
    {
        UnloadAllPlugins();
        if (display_ != nullptr)
        {
            distimgui_display_destroy(display_);
            display_ = nullptr;
        }
        distimgui_host_services_reset();
        if (owns_context_ && ImGui::GetCurrentContext() != nullptr)
        {
            ImGui::DestroyContext();
        }
        owns_context_ = false;
        initialized_ = false;
        running_ = false;
        pending_backend_.clear();
        pending_font_driver_.clear();
        pending_fullscreen_ = -1;
    }

    /* --- fullscreen / windowed --- */
    bool IsFullscreen() const
    {
        return display_ != nullptr && distimgui_display_is_fullscreen(display_) != 0;
    }
    bool RequestFullscreen(bool fullscreen)
    {
        pending_fullscreen_ = fullscreen ? 1 : 0;
        return true;
    }
    bool ToggleFullscreen()
    {
        return RequestFullscreen(!IsFullscreen());
    }

    /* --- visual backend --- */
    int BackendCount() const
    {
        return distimgui_backend_count();
    }
    const char* BackendName(int index) const
    {
        return distimgui_backend_name(index);
    }
    const char* CurrentBackend() const
    {
        return distimgui_backend_current();
    }

    bool RequestBackend(const char* name)
    {
        if (name == nullptr || name[0] == '\0')
        {
            error_ = "empty backend name";
            return false;
        }
        bool found = false;
        for (int i = 0; i < distimgui_backend_count(); i++)
        {
            const char* candidate = distimgui_backend_name(i);
            if (candidate != nullptr && std::strcmp(candidate, name) == 0)
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            error_ = std::string("visual backend '") + name + "' is not registered";
            return false;
        }
        pending_backend_ = name;
        return true;
    }

    /* --- font rasterizer --- */
    int FontDriverCount() const
    {
        return distimgui_fonts_count();
    }
    const char* FontDriverName(int index) const
    {
        return distimgui_fonts_name(index);
    }
    const char* CurrentFontDriver() const
    {
        return distimgui_fonts_selected();
    }

    bool RequestFontDriver(const char* name)
    {
        if (name == nullptr || name[0] == '\0')
        {
            error_ = "empty font rasterizer name";
            return false;
        }
        bool found = false;
        for (int i = 0; i < distimgui_fonts_count(); i++)
        {
            const char* candidate = distimgui_fonts_name(i);
            if (candidate != nullptr && std::strcmp(candidate, name) == 0)
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            error_ = std::string("font rasterizer '") + name + "' is not registered";
            return false;
        }
        pending_font_driver_ = name;
        return true;
    }

    /* --- isolated plugins --- */
    bool LoadPlugin(const std::string& path, std::string* out_error = nullptr)
    {
        if (!initialized_)
        {
            SetPluginError("call Initialize() before loading plugins", out_error);
            return false;
        }
        if (FindPlugin(path) != nullptr)
        {
            return true;
        }
        distimgui_plugin_handle* handle = distimgui_loader_plugin_open(path.c_str());
        if (handle == nullptr)
        {
            SetPluginError(distimgui_loader_error(), out_error);
            return false;
        }
        const char* reason = nullptr;
        const int32_t code = distimgui_loader_plugin_init(handle, distimgui_host_services_instance(), &reason);
        if (code != DISTIMGUI_PLUGIN_OK)
        {
            std::string message = reason != nullptr && reason[0] != '\0' ? reason : "plugin init failed";
            distimgui_loader_plugin_close(handle);
            SetPluginError(message, out_error);
            return false;
        }
        LoadedPlugin entry;
        entry.path = path;
        entry.handle = handle;
        plugins_.push_back(entry);
        error_.clear();
        return true;
    }

    bool UnloadPlugin(const std::string& path)
    {
        for (std::size_t i = 0; i < plugins_.size(); i++)
        {
            if (plugins_[i].path == path)
            {
                distimgui_loader_plugin_shutdown(plugins_[i].handle);
                distimgui_loader_plugin_close(plugins_[i].handle);
                plugins_.erase(plugins_.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    bool IsPluginLoaded(const std::string& path) const
    {
        return FindPlugin(path) != nullptr;
    }

    const distimgui_plugin_info* PluginInfo(const std::string& path) const
    {
        const LoadedPlugin* plugin = FindPlugin(path);
        return plugin != nullptr ? distimgui_loader_plugin_info(plugin->handle) : nullptr;
    }

    const char* PluginManifest(const std::string& path) const
    {
        const LoadedPlugin* plugin = FindPlugin(path);
        return plugin != nullptr ? distimgui_loader_plugin_manifest(plugin->handle) : nullptr;
    }

    void UnloadAllPlugins()
    {
        for (std::size_t i = plugins_.size(); i > 0; i--)
        {
            LoadedPlugin& plugin = plugins_[i - 1];
            distimgui_loader_plugin_shutdown(plugin.handle);
            distimgui_loader_plugin_close(plugin.handle);
        }
        plugins_.clear();
    }

    std::size_t PluginCount() const
    {
        return plugins_.size();
    }
    const char* PluginPath(std::size_t index) const
    {
        return index < plugins_.size() ? plugins_[index].path.c_str() : nullptr;
    }

    /* --- screenshots (visual debugging) --- */
    bool RequestScreenshot(const std::string& bmp_path = std::string())
    {
        if (display_ == nullptr)
        {
            error_ = "no active display for a screenshot";
            return false;
        }
        if (distimgui_display_screenshot(display_, bmp_path.empty() ? nullptr : bmp_path.c_str()) != 0)
        {
            error_ = "screenshot request failed";
            return false;
        }
        return true;
    }

    bool LastScreenshot(std::vector<unsigned char>& rgba, int* width = nullptr, int* height = nullptr) const
    {
        if (display_ == nullptr)
        {
            return false;
        }
        int w = 0;
        int h = 0;
        if (distimgui_display_screenshot_rgba(display_, nullptr, 0, &w, &h) != 0 || w <= 0 || h <= 0)
        {
            return false;
        }
        rgba.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u);
        if (distimgui_display_screenshot_rgba(display_, rgba.data(), static_cast<int>(rgba.size()), &w, &h) != 0)
        {
            rgba.clear();
            return false;
        }
        if (width != nullptr)
        {
            *width = w;
        }
        if (height != nullptr)
        {
            *height = h;
        }
        return true;
    }

private:
    struct LoadedPlugin
    {
        std::string path;
        distimgui_plugin_handle* handle = nullptr;
    };

    const LoadedPlugin* FindPlugin(const std::string& path) const
    {
        for (std::size_t i = 0; i < plugins_.size(); i++)
        {
            if (plugins_[i].path == path)
            {
                return &plugins_[i];
            }
        }
        return nullptr;
    }

    void SetPluginError(const std::string& message, std::string* out_error)
    {
        error_ = message;
        if (out_error != nullptr)
        {
            *out_error = message;
        }
    }

    bool CreateDisplay(std::string& error)
    {
        distimgui_display_desc desc = {};
        desc.width = params_.window.width;
        desc.height = params_.window.height;
        desc.title = params_.window.title.c_str();
        desc.visible = params_.window.visible ? 1 : 0;
        desc.viewports = params_.window.viewports ? 1 : 0;
        if (distimgui_display_create(&desc, &display_) != 0 || display_ == nullptr)
        {
            display_ = nullptr;
            error = "distimgui_display_create failed (backend '" + std::string(distimgui_backend_current()) + "')";
            return false;
        }
        distimgui_host_services_invalidate_textures();
        return true;
    }

    void ApplyBackend(const std::string& requested)
    {
        const std::string previous = distimgui_backend_current();
        if (requested == previous)
        {
            return;
        }
        if (display_ != nullptr)
        {
            distimgui_display_destroy(display_);
            display_ = nullptr;
        }
        if (distimgui_backend_select(requested.c_str()) != 0)
        {
            error_ = "visual backend '" + requested + "' is not registered";
            distimgui_backend_select(previous.c_str());
        }
        else
        {
            std::string error;
            if (CreateDisplay(error))
            {
                error_.clear();
                return;
            }
            error_ = error;
            distimgui_backend_select(previous.c_str());
        }
        std::string fallback_error;
        if (!CreateDisplay(fallback_error))
        {
            error_ += "; fallback failed: " + fallback_error;
        }
    }

    RunnerParams params_;
    distimgui_display* display_ = nullptr;
    bool initialized_ = false;
    bool owns_context_ = false;
    bool running_ = false;
    bool stop_requested_ = false;
    std::string pending_backend_;
    std::string pending_font_driver_;
    int pending_fullscreen_ = -1;
    std::string error_;
    std::vector<LoadedPlugin> plugins_;
};

inline int Run(const RunnerParams& params)
{
    Runner runner(params);
    return runner.Run();
}
}  // namespace distimgui
