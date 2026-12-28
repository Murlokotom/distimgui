// Template application: draws the template gadget using the selected plugin mode.
// Build mode is chosen with DISTIMGUI_TEMPLATE_STATIC, DISTIMGUI_TEMPLATE_SHARED or
// DISTIMGUI_TEMPLATE_IPLUGIN (the isolated plugin DLL is loaded at runtime).

#include "distimgui_template/gadget.hpp"

#include "imgui.h"

#include "dist/distimgui_config.h"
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
#else
#include <unistd.h>
#endif

namespace
{
const char* const kPluginFileName =
#if defined(_WIN32)
    "libdistimgui_template_iplugin.dll";
#else
    "libdistimgui_template_iplugin.so";
#endif

const char* ModeName()
{
#if defined(DISTIMGUI_TEMPLATE_STATIC)
    return "STATIC";
#elif defined(DISTIMGUI_TEMPLATE_SHARED)
    return "SHARED";
#else
    return "IPLUGIN";
#endif
}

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
}  // namespace

int main(int argc, char** argv)
{
    bool smoke = false;
    std::string plugin_path;
    const std::filesystem::path exe_dir = ExecutableDir(argc > 0 && argv[0] != nullptr ? argv[0] : nullptr);
    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "--smoke") == 0)
        {
            smoke = true;
        }
        else if (std::strcmp(argv[i], "--plugin") == 0 && i + 1 < argc)
        {
            plugin_path = argv[++i];
        }
    }
    if (std::getenv("DISTIMGUI_TEMPLATE_SMOKE") != nullptr)
    {
        smoke = true;
    }

    int clicks = 0;
    float amount = 0.5f;
    distimgui::RunnerParams params;
    params.window.title = std::string("DistImGui template gadget (") + ModeName() + ")";
    params.window.width = 800;
    params.window.height = 500;
    params.window.visible = !smoke;
    params.backend = "";
    params.font_driver = "stb_truetype";
    params.show_gui = [&clicks, &amount]()
    {
        ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(440.0f, 220.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Template gadget");
        ImGui::Text("packing: %s, mode: %s", DISTIMGUI_PACKING_NAME, ModeName());
#if defined(DISTIMGUI_TEMPLATE_IPLUGIN)
        if (!DistImGuiTemplate::Available())
        {
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "isolated plugin is not loaded");
        }
        else
        {
            DistImGuiTemplate::Gadget(&clicks, &amount);
        }
#else
        DistImGuiTemplate::Gadget(&clicks, &amount);
#endif
        ImGui::End();
    };

    distimgui::Runner runner(params);
    if (!runner.Initialize())
    {
        std::fprintf(stderr, "template_app: %s\n", runner.Error().c_str());
        return 2;
    }

#if defined(DISTIMGUI_TEMPLATE_IPLUGIN)
    if (plugin_path.empty())
    {
        const std::filesystem::path beside_exe = exe_dir / kPluginFileName;
        std::error_code ec;
        plugin_path = beside_exe.string();
        if (!std::filesystem::exists(beside_exe, ec))
        {
            const std::filesystem::path in_lib = exe_dir.parent_path() / "lib" / kPluginFileName;
            if (std::filesystem::exists(in_lib, ec))
            {
                plugin_path = in_lib.string();
            }
        }
    }
    std::string error;
    if (!runner.LoadPlugin(plugin_path, &error))
    {
        std::fprintf(stderr, "template_app: cannot load isolated plugin '%s': %s\n", plugin_path.c_str(), error.c_str());
        runner.Shutdown();
        return 3;
    }
    if (!DistImGuiTemplate::Available())
    {
        std::fprintf(stderr, "template_app: isolated plugin did not register its widget table\n");
        runner.Shutdown();
        return 4;
    }
#endif

    int exit_code = 0;
    if (smoke)
    {
        const int total_frames = 8;
        for (int frame = 0; frame < total_frames; frame++)
        {
            if (!runner.BeginFrame())
            {
                exit_code = 5;
                break;
            }
            params.show_gui();
            runner.EndFrame();
            if (!runner.Error().empty())
            {
                std::fprintf(stderr, "template_app: frame %d: %s\n", frame, runner.Error().c_str());
                exit_code = 6;
                break;
            }
        }
        if (exit_code == 0)
        {
            std::printf("template_app (%s) smoke: ok (%d frames, backend %s)\n", ModeName(), total_frames, runner.CurrentBackend());
        }
    }
    else
    {
        runner.Run();
        if (!runner.Error().empty())
        {
            std::fprintf(stderr, "template_app: %s\n", runner.Error().c_str());
            exit_code = 7;
        }
    }
    runner.Shutdown();
    return exit_code;
}
