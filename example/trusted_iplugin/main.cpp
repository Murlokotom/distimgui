// trusted_iplugin: host application for the trusted Dear ImGui demo plugin.
//
// The standard Dear ImGui demo window is drawn by an isolated plugin built with
// DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI (demo_plugin.cpp, libdistimgui_demo_iplugin). The host
// only configures distimgui::Runner, loads the plugin and draws a small status window; the plugin
// calls ImGui::ShowDemoWindow() through the generated function table.

#include "imgui.h"

#include "sdk/distimgui_runner.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#ifdef LoadString
#undef LoadString
#endif
#else
#include <unistd.h>
#endif

namespace
{
const char* const kPluginFileName =
#if defined(_WIN32)
    "libdistimgui_demo_iplugin.dll";
#else
    "libdistimgui_demo_iplugin.so";
#endif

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
    return ec ? std::filesystem::current_path() : path.parent_path();
}

std::string PluginPath(const std::filesystem::path& exe_dir)
{
    std::error_code ec;
    const std::filesystem::path beside_exe = exe_dir / kPluginFileName;
    if (std::filesystem::exists(beside_exe, ec))
    {
        return beside_exe.string();
    }
    const std::filesystem::path in_lib = exe_dir.parent_path() / "lib" / kPluginFileName;
    if (std::filesystem::exists(in_lib, ec))
    {
        return in_lib.string();
    }
    return beside_exe.string();
}
}  // namespace

int main(int argc, char** argv)
{
    bool smoke = false;
    std::string backend_override;
    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "--smoke") == 0)
        {
            smoke = true;
        }
        else if (std::strcmp(argv[i], "--backend") == 0 && i + 1 < argc)
        {
            backend_override = argv[++i];
        }
        else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0)
        {
            std::printf("usage: trusted_iplugin [--smoke] [--backend OPENGL3_GLFW|DX11_WIN32]\n");
            return 0;
        }
    }

    const std::filesystem::path exe_dir = ExecutableDir(argc > 0 ? argv[0] : nullptr);
    const std::string plugin_path = PluginPath(exe_dir);

    distimgui::Runner runner;
    distimgui::RunnerParams& params = runner.Params();
    params.window.title = "distimgui trusted_iplugin example - trusted Dear ImGui demo plugin";
    params.window.width = 1440;
    params.window.height = 900;
    params.window.visible = !smoke;
    params.font_driver = "stb_truetype";
#if defined(_WIN32)
    const char* const default_backend = "DX11_WIN32";
#else
    const char* const default_backend = "OPENGL3_GLFW";
#endif
    params.backend = backend_override.empty() ? default_backend : backend_override;
    params.plugin_recovery = [](const distimgui::PluginErrorInfo& info)
    {
        std::fprintf(stderr, "trusted_iplugin: %s\n", info.message.c_str());
    };
    params.show_gui = [&runner, &plugin_path]()
    {
        ImGui::SetNextWindowPos(ImVec2(440.0f, 20.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(420.0f, 220.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("trusted_iplugin");
        ImGui::TextUnformatted("Dear ImGui demo is drawn by an isolated trusted plugin.");
        ImGui::TextWrapped("plugin: %s", plugin_path.c_str());
        ImGui::SeparatorText("Plugins");
        if (runner.PluginCount() > 0)
        {
            ImGui::TextColored(ImVec4(0.45f, 0.95f, 0.45f, 1.0f), "demo.trusted: loaded (TRUSTED_IMGUI)");
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "demo.trusted: not loaded");
        }
        for (std::size_t i = 0; i < runner.DisabledPluginCount(); i++)
        {
            const char* status = runner.DisabledPluginStatus(i);
            if (status != nullptr)
            {
                ImGui::TextWrapped("%s", status);
            }
        }
        if (!runner.Error().empty())
        {
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", runner.Error().c_str());
        }
        ImGui::SeparatorText("Visual driver");
        const char* current_backend = runner.CurrentBackend();
        if (ImGui::BeginCombo("Driver", current_backend != nullptr && current_backend[0] != '\0' ? current_backend : "(none)"))
        {
            for (int i = 0; i < runner.BackendCount(); i++)
            {
                const char* name = runner.BackendName(i);
                const bool selected = std::strcmp(name, current_backend != nullptr ? current_backend : "") == 0;
                if (ImGui::Selectable(name, selected) && !selected)
                {
                    runner.RequestBackend(name);
                }
                if (selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::End();
    };

    if (!runner.Initialize())
    {
        std::fprintf(stderr, "trusted_iplugin: %s\n", runner.Error().c_str());
        return 3;
    }

    std::string error;
    if (!runner.LoadPlugin(plugin_path, &error))
    {
        std::fprintf(stderr, "trusted_iplugin: cannot load trusted demo plugin '%s': %s\n", plugin_path.c_str(), error.c_str());
        runner.Shutdown();
        return 3;
    }

    int exit_code = 0;
    if (smoke)
    {
        const int total_frames = 30;
        for (int frame = 0; frame < total_frames; frame++)
        {
            if (!runner.BeginFrame())
            {
                exit_code = 5;
                break;
            }
            if (runner.FrameCorrupted())
            {
                std::fprintf(stderr, "trusted_iplugin: smoke: plugin frame corrupted at frame %d\n", frame);
                exit_code = 6;
                break;
            }
            params.show_gui();
            runner.EndFrame();
            if (!runner.Error().empty())
            {
                std::fprintf(stderr, "trusted_iplugin: smoke error at frame %d: %s\n", frame, runner.Error().c_str());
                exit_code = 7;
                break;
            }
            if (runner.DisabledPluginCount() != 0)
            {
                std::fprintf(stderr, "trusted_iplugin: smoke: plugin disabled after error at frame %d\n", frame);
                exit_code = 8;
                break;
            }
        }
        if (exit_code == 0 && runner.PluginCount() != 1)
        {
            std::fprintf(stderr, "trusted_iplugin: smoke: trusted demo plugin is not loaded\n");
            exit_code = 9;
        }
        if (exit_code == 0)
        {
            std::printf("trusted_iplugin smoke: ok (%d frames, backend %s, trusted plugin demo.trusted, Dear ImGui demo)\n",
                        total_frames,
                        runner.CurrentBackend());
        }
    }
    else
    {
        while (runner.BeginFrame())
        {
            params.show_gui();
            runner.EndFrame();
        }
    }

    runner.Shutdown();
    return exit_code;
}
