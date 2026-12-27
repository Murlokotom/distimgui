// usertest: interactive test application for distimgui SEPARATED_SHARED + backend plugins
// (OPENGL3_GLFW / DX11_WIN32) + the three IPLUGIN widget plugins, driven by DistImGuiLua.
//
// The host only configures distimgui::Runner, loads the DistImGuiLua IPLUGIN and the three widget
// plugins through DistImGuiLua's C++ module API, and executes usertest.lua every frame. All plugin
// UI and plugin API calls live in usertest.lua.
//
// Run with --smoke for a hidden automated pass that also resizes the window on both backends.

#include "distimgui_lua/lua.hpp"

#include "imgui.h"

#include "dist/distimgui_config.h"
#include "sdk/distimgui_runner.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace
{
const char* const kDllExtension =
#if defined(_WIN32)
    ".dll";
#else
    ".so";
#endif

struct NativePluginSlot
{
    const char* title = "";
    const char* module_id = "";
    const char* dll_stem = "";
    int handle = 0;
    std::string error;
};

struct App
{
    bool smoke = false;
    bool show_demo = false;
    int frames = 0;
    int screenshot_index = 0;
    int smoke_dx11_shot_w = 0;
    int smoke_dx11_shot_h = 0;
    int smoke_dx11_client_w = 0;
    int smoke_dx11_client_h = 0;
    int smoke_gl_shot_w = 0;
    int smoke_gl_shot_h = 0;
    int smoke_gl_client_w = 0;
    int smoke_gl_client_h = 0;
    bool lua_plugin_loaded = false;
    bool script_loaded = false;
    std::string lua_error;
    std::string screenshot_status;
    distimgui::Runner runner;
    std::filesystem::path exe_dir;
    std::vector<NativePluginSlot> plugins;
};

std::filesystem::path ExecutableDir(const char* argv0)
{
#if defined(_WIN32)
    char buffer[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameA(nullptr, buffer, static_cast<DWORD>(sizeof(buffer)));
    if (length > 0 && length < sizeof(buffer))
    {
        return std::filesystem::path(std::string(buffer, length)).parent_path();
    }
#elif defined(__linux__)
    char buffer[4096] = {};
    const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length > 0)
    {
        buffer[length] = '\0';
        return std::filesystem::path(std::string(buffer, static_cast<std::size_t>(length))).parent_path();
    }
#endif
    std::error_code ec;
    const std::filesystem::path path = std::filesystem::weakly_canonical(std::filesystem::absolute(argv0), ec);
    if (!ec)
    {
        return path.parent_path();
    }
    return std::filesystem::current_path();
}

std::string PluginPath(const App& app, const char* dll_stem)
{
    const std::filesystem::path name = std::string(dll_stem) + kDllExtension;
    const std::filesystem::path beside_exe = app.exe_dir / name;
    std::error_code ec;
    if (std::filesystem::exists(beside_exe, ec))
    {
        return beside_exe.string();
    }
    // CMake installs shared libraries to lib/ on Unix (the executable lives in bin/).
    const std::filesystem::path in_lib = app.exe_dir.parent_path() / "lib" / name;
    if (std::filesystem::exists(in_lib, ec))
    {
        return in_lib.string();
    }
    return beside_exe.string();
}

#if defined(_WIN32)
HWND FindMainWindow(const App& app)
{
    return FindWindowA(nullptr, app.runner.Params().window.title.c_str());
}

bool SmokeResizeWindow(const App& app, int width, int height)
{
    HWND hwnd = FindMainWindow(app);
    if (hwnd == nullptr)
    {
        return false;
    }
    return SetWindowPos(hwnd, nullptr, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) != 0;
}

bool SmokeClientSize(const App& app, int* width, int* height)
{
    HWND hwnd = FindMainWindow(app);
    RECT rect = {};
    if (hwnd == nullptr || GetClientRect(hwnd, &rect) == 0)
    {
        return false;
    }
    *width = rect.right - rect.left;
    *height = rect.bottom - rect.top;
    return *width > 0 && *height > 0;
}
#else
bool SmokeResizeWindow(const App&, int, int)
{
    return true;
}
bool SmokeClientSize(const App&, int* width, int* height)
{
    *width = 0;
    *height = 0;
    return false;
}
#endif

void LuaLog(void*, int level, const char* text)
{
    if (level >= 1 && text != nullptr)
    {
        std::fprintf(stderr, "[lua] %s\n", text);
    }
}

bool LoadLuaHost(App& app)
{
    if (app.lua_plugin_loaded)
    {
        return true;
    }
    app.lua_error.clear();
    const std::string path = PluginPath(app, "libdistimgui_lua_iplugin");
    if (!app.runner.LoadPlugin(path, &app.lua_error))
    {
        return false;
    }
    app.lua_plugin_loaded = true;
    if (!DistImGuiLua::Initialize())
    {
        app.lua_error = "DistImGuiLua::Initialize failed";
        return false;
    }
    DistImGuiLua::SetLogCallback(&LuaLog, nullptr);
    DistImGuiLua::ClearTrustedPaths();
    DistImGuiLua::SetRootPath(app.exe_dir.string().c_str());
    if (!DistImGuiLua::AddTrustedPath(app.exe_dir.string().c_str()))
    {
        app.lua_error = "cannot add usertest directory as a trusted path";
        return false;
    }
    if (!DistImGuiLua::LoadFile("usertest", "usertest.lua"))
    {
        app.lua_error = DistImGuiLua::LastError();
        return false;
    }
    if (!DistImGuiLua::ScriptSetAllowNativeModules("usertest", true))
    {
        app.lua_error = "cannot enable native modules for usertest script";
        return false;
    }
    app.script_loaded = true;
    return true;
}

bool LoadNativePlugin(App& app, NativePluginSlot& slot)
{
    if (slot.handle > 0)
    {
        return true;
    }
    slot.error.clear();
    if (!app.script_loaded)
    {
        slot.error = "Lua script is not loaded";
        return false;
    }
    const std::string path = PluginPath(app, slot.dll_stem);
    const int handle = DistImGuiLua::LoadNativeModule("usertest", path.c_str());
    if (handle <= 0)
    {
        slot.error = DistImGuiLua::LastError();
        return false;
    }
    slot.handle = handle;
    return true;
}

void UnloadNativePlugin(App& app, NativePluginSlot& slot)
{
    if (slot.handle <= 0)
    {
        return;
    }
    DistImGuiLua::UnloadNativeModule("usertest", slot.handle);
    slot.handle = 0;
}

void LoadAllPlugins(App& app)
{
    for (NativePluginSlot& slot : app.plugins)
    {
        LoadNativePlugin(app, slot);
    }
}

void UnloadAllPlugins(App& app)
{
    for (NativePluginSlot& slot : app.plugins)
    {
        UnloadNativePlugin(app, slot);
    }
}

void AddPlugin(App& app, const char* title, const char* module_id, const char* dll_stem)
{
    NativePluginSlot slot;
    slot.title = title;
    slot.module_id = module_id;
    slot.dll_stem = dll_stem;
    app.plugins.push_back(slot);
}

void DrawLuaScript(App& app)
{
    if (!app.script_loaded)
    {
        return;
    }
    if (!DistImGuiLua::ExecScript("usertest"))
    {
        app.lua_error = DistImGuiLua::LastError();
    }
    else
    {
        app.lua_error.clear();
    }
}

void BuildUi(App& app)
{
    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 520.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("usertest");

    ImGui::Text("packing: %s", DISTIMGUI_PACKING_NAME);
    ImGui::Text("ABI: %.16s...", DISTIMGUI_ABI_HASH);
    ImGui::TextUnformatted("plugin UI: usertest.lua via DistImGuiLua");

    ImGui::SeparatorText("Visual driver");
    const char* current_backend = app.runner.CurrentBackend();
    if (ImGui::BeginCombo("Driver", current_backend != nullptr && current_backend[0] != '\0' ? current_backend : "(none)"))
    {
        for (int i = 0; i < app.runner.BackendCount(); i++)
        {
            const char* name = app.runner.BackendName(i);
            const bool selected = std::strcmp(name, current_backend != nullptr ? current_backend : "") == 0;
            if (ImGui::Selectable(name, selected) && !selected)
            {
                app.runner.RequestBackend(name);
            }
            if (selected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Text("registered backends: %d", app.runner.BackendCount());

    ImGui::SeparatorText("Font driver");
    const char* current_font = app.runner.CurrentFontDriver();
    if (ImGui::BeginCombo("Rasterizer", current_font != nullptr && current_font[0] != '\0' ? current_font : "(none)"))
    {
        for (int i = 0; i < app.runner.FontDriverCount(); i++)
        {
            const char* name = app.runner.FontDriverName(i);
            const bool selected = std::strcmp(name, current_font != nullptr ? current_font : "") == 0;
            if (ImGui::Selectable(name, selected) && !selected)
            {
                app.runner.RequestFontDriver(name);
            }
            if (selected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }

    if (!app.runner.Error().empty())
    {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", app.runner.Error().c_str());
    }

    ImGui::SeparatorText("Plugins via DistImGuiLua");
    for (std::size_t i = 0; i < app.plugins.size(); i++)
    {
        NativePluginSlot& slot = app.plugins[i];
        ImGui::PushID(static_cast<int>(i));
        bool loaded = slot.handle > 0;
        if (ImGui::Checkbox("Loaded", &loaded))
        {
            if (loaded)
            {
                LoadNativePlugin(app, slot);
            }
            else
            {
                UnloadNativePlugin(app, slot);
            }
        }
        ImGui::SameLine();
        ImGui::Text("%s", slot.title);
        if (slot.handle > 0)
        {
            ImGui::TextColored(ImVec4(0.45f, 0.95f, 0.45f, 1.0f), "  loaded (module handle %d)", slot.handle);
        }
        else if (!slot.error.empty())
        {
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "  %s", slot.error.c_str());
        }
        else
        {
            ImGui::TextDisabled("  unloaded");
        }
        ImGui::PopID();
    }

    if (ImGui::Button("Load all"))
    {
        LoadAllPlugins(app);
    }
    ImGui::SameLine();
    if (ImGui::Button("Unload all"))
    {
        UnloadAllPlugins(app);
    }

    if (!app.lua_error.empty())
    {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "Lua: %s", app.lua_error.c_str());
    }

    ImGui::SeparatorText("Debug");
    bool fullscreen = app.runner.IsFullscreen();
    if (ImGui::Checkbox("Fullscreen (F11)", &fullscreen))
    {
        app.runner.RequestFullscreen(fullscreen);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F11, false))
    {
        app.runner.ToggleFullscreen();
    }
    if (ImGui::Button("Screenshot"))
    {
        const std::string path = (app.exe_dir / ("usertest_screenshot_" + std::to_string(++app.screenshot_index) + ".bmp")).string();
        if (app.runner.RequestScreenshot(path))
        {
            app.screenshot_status = "screenshot -> " + path;
        }
        else
        {
            app.screenshot_status = "screenshot failed: " + app.runner.Error();
        }
    }
    if (!app.screenshot_status.empty())
    {
        ImGui::TextWrapped("%s", app.screenshot_status.c_str());
    }
    ImGui::Checkbox("Show Dear ImGui demo", &app.show_demo);
    ImGui::End();

    if (app.show_demo)
    {
        ImGui::ShowDemoWindow(&app.show_demo);
    }

    DrawLuaScript(app);
}

bool HasBackend(const App& app, const char* name)
{
    for (int i = 0; i < app.runner.BackendCount(); i++)
    {
        const char* candidate = app.runner.BackendName(i);
        if (candidate != nullptr && std::strcmp(candidate, name) == 0)
        {
            return true;
        }
    }
    return false;
}

void SmokeStep(App& app, int frame)
{
    if (frame == 3 && app.runner.BackendCount() > 1)
    {
        const char* current = app.runner.CurrentBackend();
        for (int i = 0; i < app.runner.BackendCount(); i++)
        {
            const char* name = app.runner.BackendName(i);
            if (std::strcmp(name, current != nullptr ? current : "") != 0)
            {
                app.runner.RequestBackend(name);
                break;
            }
        }
    }
    if (frame == 15)
    {
        UnloadNativePlugin(app, app.plugins[0]);
    }
    if (frame == 18)
    {
        LoadNativePlugin(app, app.plugins[0]);
    }
    if (frame == 25 && app.runner.BackendCount() > 1)
    {
        const char* current = app.runner.CurrentBackend();
        const char* target = "OPENGL3_GLFW";
        if (current != nullptr && std::strcmp(current, target) == 0)
        {
            target = nullptr;
            for (int i = 0; i < app.runner.BackendCount(); i++)
            {
                if (std::strcmp(app.runner.BackendName(i), current) != 0)
                {
                    target = app.runner.BackendName(i);
                    break;
                }
            }
        }
        if (target != nullptr)
        {
            app.runner.RequestBackend(target);
        }
    }
    if (frame == 28)
    {
        // Also exercise runtime font rasterizer switching.
        const char* current = app.runner.CurrentFontDriver();
        for (int i = 0; i < app.runner.FontDriverCount(); i++)
        {
            const char* name = app.runner.FontDriverName(i);
            if (std::strcmp(name, current != nullptr ? current : "") != 0)
            {
                app.runner.RequestFontDriver(name);
                break;
            }
        }
    }
}
}  // namespace

int main(int argc, char** argv)
{
    App app;
    std::string backend_override;
    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "--smoke") == 0)
        {
            app.smoke = true;
        }
        else if (std::strcmp(argv[i], "--backend") == 0 && i + 1 < argc)
        {
            backend_override = argv[++i];
        }
        else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0)
        {
            std::printf("usage: usertest [--smoke] [--backend OPENGL3_GLFW|DX11_WIN32]\n");
            return 0;
        }
    }
    app.exe_dir = ExecutableDir(argc > 0 ? argv[0] : nullptr);

    distimgui::RunnerParams& params = app.runner.Params();
    params.window.title = "distimgui usertest - Lua plugins + runtime backend switching";
    params.window.width = 1600;
    params.window.height = 1000;
    params.window.visible = !app.smoke;
    params.font_driver = "stb_truetype";
    params.backend = backend_override.empty() ? "OPENGL3_GLFW" : backend_override;
    if (!HasBackend(app, params.backend.c_str()))
    {
        std::fprintf(stderr, "usertest: backend '%s' is not registered\n", params.backend.c_str());
        return 3;
    }

    if (!app.runner.Initialize())
    {
        std::fprintf(stderr, "usertest: %s\n", app.runner.Error().c_str());
        return 3;
    }

    if (!LoadLuaHost(app))
    {
        std::fprintf(stderr, "usertest: cannot load DistImGuiLua or usertest.lua: %s\n", app.lua_error.c_str());
        app.runner.Shutdown();
        return 3;
    }

    AddPlugin(app, "ColorTextEdit", "colortextedit", "libdistimgui_colortextedit_iplugin");
    AddPlugin(app, "VisualNodeSystem", "visualnodesystem", "libdistimgui_visualnodesystem_iplugin");
    AddPlugin(app, "RichMd", "richmd", "libdistimgui_richmd_iplugin");
    for (NativePluginSlot& slot : app.plugins)
    {
        if (!LoadNativePlugin(app, slot))
        {
            std::fprintf(stderr, "usertest: cannot load %s: %s\n", slot.title, slot.error.c_str());
        }
    }

    int exit_code = 0;
    if (app.smoke)
    {
        const int total_frames = 40;
        const std::string shot_dx11 = (app.exe_dir / "usertest_smoke_dx11.bmp").string();
        const std::string shot_gl = (app.exe_dir / "usertest_smoke_opengl3.bmp").string();
        for (int frame = 0; frame < total_frames; frame++)
        {
            if (!app.runner.BeginFrame())
            {
                break;
            }
            // Exercise window resize on both backends: DX11 must resize its swap-chain buffers,
            // GLFW must follow the new framebuffer size without breaking mouse coordinates/fonts.
            if (frame == 6)
            {
                SmokeResizeWindow(app, 1200, 800);
            }
            if (frame == 7)
            {
                app.runner.RequestScreenshot(shot_dx11);
            }
            if (frame == 30)
            {
                SmokeResizeWindow(app, 1000, 700);
            }
            if (frame == 32)
            {
                app.runner.RequestScreenshot(shot_gl);
            }
            BuildUi(app);
            app.runner.EndFrame();
            if (frame == 7)
            {
                std::vector<unsigned char> rgba;
                int w = 0;
                int h = 0;
                app.runner.LastScreenshot(rgba, &w, &h);
                SmokeClientSize(app, &app.smoke_dx11_client_w, &app.smoke_dx11_client_h);
                app.smoke_dx11_shot_w = w;
                app.smoke_dx11_shot_h = h;
            }
            if (frame == 32)
            {
                std::vector<unsigned char> rgba;
                int w = 0;
                int h = 0;
                app.runner.LastScreenshot(rgba, &w, &h);
                SmokeClientSize(app, &app.smoke_gl_client_w, &app.smoke_gl_client_h);
                app.smoke_gl_shot_w = w;
                app.smoke_gl_shot_h = h;
            }
            SmokeStep(app, frame);
            if (!app.runner.Error().empty())
            {
                std::fprintf(stderr, "usertest: smoke error at frame %d: %s\n", frame, app.runner.Error().c_str());
                break;
            }
            if (!app.lua_error.empty())
            {
                std::fprintf(stderr, "usertest: smoke Lua error at frame %d: %s\n", frame, app.lua_error.c_str());
                exit_code = 9;
                break;
            }
            app.frames++;
        }
        if (app.smoke_dx11_client_w > 0 && (app.smoke_dx11_shot_w != app.smoke_dx11_client_w || app.smoke_dx11_shot_h != app.smoke_dx11_client_h))
        {
            std::fprintf(stderr,
                         "usertest: smoke: DX11 resize mismatch: screenshot %dx%d, client %dx%d\n",
                         app.smoke_dx11_shot_w,
                         app.smoke_dx11_shot_h,
                         app.smoke_dx11_client_w,
                         app.smoke_dx11_client_h);
            exit_code = 7;
        }
        if (app.smoke_gl_client_w > 0 && (app.smoke_gl_shot_w != app.smoke_gl_client_w || app.smoke_gl_shot_h != app.smoke_gl_client_h))
        {
            std::fprintf(stderr,
                         "usertest: smoke: OpenGL resize mismatch: screenshot %dx%d, client %dx%d\n",
                         app.smoke_gl_shot_w,
                         app.smoke_gl_shot_h,
                         app.smoke_gl_client_w,
                         app.smoke_gl_client_h);
            exit_code = 8;
        }
        for (const NativePluginSlot& slot : app.plugins)
        {
            if (slot.handle <= 0 || !slot.error.empty())
            {
                std::fprintf(stderr, "usertest: smoke: plugin %s failed: %s\n", slot.title, slot.error.c_str());
                exit_code = 4;
            }
        }
        if (!app.lua_error.empty())
        {
            std::fprintf(stderr, "usertest: smoke: Lua error: %s\n", app.lua_error.c_str());
            exit_code = 9;
        }
        std::vector<unsigned char> last_rgba;
        int last_w = 0;
        int last_h = 0;
        if (!app.runner.LastScreenshot(last_rgba, &last_w, &last_h) || last_w <= 0 || last_h <= 0)
        {
            std::fprintf(stderr, "usertest: smoke: no screenshot captured\n");
            exit_code = 5;
        }
        if (app.frames < total_frames || !app.runner.Error().empty())
        {
            std::fprintf(stderr, "usertest: smoke failed: frames=%d error=%s\n", app.frames, app.runner.Error().c_str());
            exit_code = 6;
        }
        if (exit_code == 0)
        {
            std::printf("usertest smoke: ok (%d frames, backend %s, font %s, screenshot %dx%d, resized DX11 %dx%d, OpenGL %dx%d, lua modules %d)\n",
                        app.frames,
                        app.runner.CurrentBackend(),
                        app.runner.CurrentFontDriver(),
                        last_w,
                        last_h,
                        app.smoke_dx11_shot_w,
                        app.smoke_dx11_shot_h,
                        app.smoke_gl_shot_w,
                        app.smoke_gl_shot_h,
                        static_cast<int>(app.plugins.size()));
        }
    }
    else
    {
        while (app.runner.BeginFrame())
        {
            BuildUi(app);
            app.runner.EndFrame();
            app.frames++;
        }
    }

    UnloadAllPlugins(app);
    if (app.lua_plugin_loaded)
    {
        if (app.script_loaded)
        {
            DistImGuiLua::ClearScripts();
            DistImGuiLua::Shutdown();
        }
        app.runner.UnloadPlugin(PluginPath(app, "libdistimgui_lua_iplugin"));
        app.lua_plugin_loaded = false;
    }
    app.runner.Shutdown();
    return exit_code;
}
