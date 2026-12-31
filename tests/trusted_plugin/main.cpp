// Trusted Dear ImGui plugin test (ADR 0023):
//   - ABI mismatch is refused at load (version, imconfig, layout, compiler family);
//   - a trusted plugin binds its private GImGui and draws through the host function table;
//   - a boundary exception unloads the failing plugin, recreates the ImGui context, rebinds the
//     remaining plugin while keeping its state, calls the application callback and shows the
//     mandatory "plugin disabled after error" status;
//   - a GCC-built host accepts a Clang-built trusted plugin when its ABI matches.

#include "imgui.h"

#include "dist/distimgui_backend.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_renderer_null.h"
#include "host/distimgui_host.h"
#include "host/distimgui_host_services.h"
#include "loader/distimgui_loader.h"
#include "sdk/distimgui_runner.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace
{
int g_failures = 0;

#define CHECK(condition, what)                                                   \
    do                                                                           \
    {                                                                            \
        if (!(condition))                                                        \
        {                                                                        \
            std::fprintf(stderr, "FAIL %s (%s:%d)\n", what, __FILE__, __LINE__); \
            g_failures++;                                                        \
        }                                                                        \
    } while (0)

struct FakeDisplay
{
    int open = 1;
};

int FakeCreate(const distimgui_display_desc*, distimgui_display** out_display)
{
    if (out_display == nullptr)
    {
        return 1;
    }
    if (distimgui_null_init() != 0)
    {
        *out_display = nullptr;
        return 2;
    }
    *out_display = reinterpret_cast<distimgui_display*>(new FakeDisplay());
    return 0;
}

int FakeNewFrame(distimgui_display* display)
{
    if (display == nullptr || !reinterpret_cast<FakeDisplay*>(display)->open)
    {
        return 1;
    }
    distimgui_null_new_frame();
    return 0;
}

void FakePresent(distimgui_display* display)
{
    if (display == nullptr)
    {
        return;
    }
    distimgui_null_render_draw_data(ImGui::GetDrawData());
    distimgui_host_services_poll();
}

void FakeDestroy(distimgui_display* display)
{
    if (display == nullptr)
    {
        return;
    }
    distimgui_null_shutdown();
    delete reinterpret_cast<FakeDisplay*>(display);
}

void RegisterFakeBackend()
{
    distimgui_backend_fns fns = {};
    fns.name = "NULL_TEST";
    fns.create = &FakeCreate;
    fns.new_frame = &FakeNewFrame;
    fns.present = &FakePresent;
    fns.destroy = &FakeDestroy;
    CHECK(distimgui_backend_register(&fns) == 0, "register null test backend");
    CHECK(distimgui_backend_select("NULL_TEST") == 0, "select null test backend");
}

void SetEnv(const char* name, const char* value)
{
#if defined(_WIN32)
    _putenv_s(name, value != nullptr ? value : "");
#else
    if (value == nullptr || value[0] == '\0')
    {
        unsetenv(name);
    }
    else
    {
        setenv(name, value, 1);
    }
#endif
}

std::string CopyPlugin(const std::string& path)
{
    std::string copy = path;
    const std::size_t dot = copy.find_last_of('.');
    if (dot == std::string::npos)
    {
        copy += "_b";
    }
    else
    {
        copy.insert(dot, "_b");
    }
    std::ifstream input(path.c_str(), std::ios::binary);
    std::ofstream output(copy.c_str(), std::ios::binary | std::ios::trunc);
    output << input.rdbuf();
    output.close();
    input.close();
    return copy;
}

std::string ReadClipboard()
{
    const distimgui_host_services* services = distimgui_host_services_instance();
    char buffer[512] = {};
    services->io_get_clipboard(services->user, buffer, sizeof(buffer));
    return std::string(buffer);
}

void TestAbiRejections(const char* plugin_path)
{
    struct Case
    {
        const char* value;
        const char* expected;
    };
    const Case cases[] = {
        {"version", "version mismatch"},
        {"imconfig", "imconfig mismatch"},
        {"layout", "layout hash mismatch"},
        {"compiler", "compiler family"},
    };
    for (const Case& test : cases)
    {
        SetEnv("DISTIMGUI_TRUSTED_BAD_ABI", test.value);
        distimgui_plugin_handle* handle = distimgui_loader_plugin_open(plugin_path);
        const std::string error = distimgui_loader_error();
        CHECK(handle == nullptr, "trusted plugin with bad ABI is rejected on load");
        CHECK(error.find(test.expected) != std::string::npos, "ABI rejection explains the mismatch");
        if (handle != nullptr)
        {
            distimgui_loader_plugin_close(handle);
        }
    }
    SetEnv("DISTIMGUI_TRUSTED_BAD_ABI", "");
}

struct RecoveryRecord
{
    int calls = 0;
    std::string module_id;
    std::string message;
};

void TestRunnerLifecycle(const char* plugin_path)
{
    RegisterFakeBackend();
    SetEnv("DISTIMGUI_TRUSTED_THROW_FRAME", "");
    SetEnv("DISTIMGUI_TRUSTED_BAD_ABI", "");

    distimgui::RunnerParams params;
    params.window.width = 320;
    params.window.height = 240;
    params.window.visible = false;
    params.backend = "NULL_TEST";
    RecoveryRecord record;
    params.plugin_recovery = [&record](const distimgui::PluginErrorInfo& info)
    {
        record.calls++;
        record.module_id = info.module_id;
        record.message = info.message;
    };
    params.show_gui = []()
    {
        ImGui::SetNextWindowPos(ImVec2(200.0f, 20.0f), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Host window"))
        {
            ImGui::TextUnformatted("host frame");
        }
        ImGui::End();
    };

    distimgui::Runner runner(params);
    CHECK(runner.Initialize(), "Runner initializes with the null test backend");
    if (!runner.Initialized())
    {
        std::fprintf(stderr, "runner error: %s\n", runner.Error().c_str());
        return;
    }

    const std::string second_path = CopyPlugin(plugin_path);
    std::string error;
    CHECK(runner.LoadPlugin(plugin_path, &error), "trusted plugin A loads");
    CHECK(runner.PluginCount() == 1, "plugin A is loaded");
    const distimgui_plugin_info* info = runner.PluginInfo(plugin_path);
    CHECK(info != nullptr && info->trusted == 1u && info->isolation == DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI, "plugin A is marked trusted");

    SetEnv("DISTIMGUI_TRUSTED_THROW_FRAME", "2");
    CHECK(runner.LoadPlugin(second_path, &error), "trusted plugin B loads");
    SetEnv("DISTIMGUI_TRUSTED_THROW_FRAME", "");
    CHECK(runner.PluginCount() == 2, "both plugins are loaded");

    // Frame 1: both plugins run and the remaining plugin's clipboard stats show all hooks fired.
    CHECK(runner.BeginFrame(), "frame 1 begins");
    CHECK(!runner.FrameCorrupted(), "frame 1 is not corrupted");
    runner.EndFrame();
    CHECK(runner.DisabledPluginCount() == 0, "no plugin disabled after frame 1");
    std::string clipboard = ReadClipboard();
    CHECK(clipboard.find("after_load=1") != std::string::npos, "after_load hook ran");
    CHECK(clipboard.find("before_unload=0") != std::string::npos, "before_unload hook has not run");
    CHECK(clipboard.find("begin=1") != std::string::npos && clipboard.find("frame=1") != std::string::npos, "begin/frame hooks ran");
    CHECK(clipboard.find("end=1") != std::string::npos, "end_frame hook ran");
    CHECK(clipboard.find("recover=0") != std::string::npos, "plugin A was not recovered yet");
    CHECK(clipboard.find("mismatch=0") != std::string::npos, "plugin private GImGui matches the host context");

    // Frame 2: plugin B throws from begin_frame; EndFrame() recovers the host.
    CHECK(runner.BeginFrame(), "frame 2 begins");
    CHECK(runner.FrameCorrupted(), "boundary exception marks the frame corrupted");
    runner.EndFrame();
    CHECK(runner.Initialized(), "Runner remains initialized after recovery");
    CHECK(runner.Display() != nullptr, "display was recreated during recovery");
    CHECK(runner.DisabledPluginCount() == 1, "failing plugin is recorded as disabled");
    CHECK(runner.PluginCount() == 1, "only the remaining plugin stays loaded");
    CHECK(runner.PluginPath(0) != nullptr && std::string(runner.PluginPath(0)) == plugin_path, "remaining plugin is A");
    const char* status = runner.DisabledPluginStatus(0);
    CHECK(status != nullptr && std::strstr(status, "plugin disabled after error") != nullptr, "mandatory disabled status is exposed");
    CHECK(record.calls == 1, "application recovery callback was called");
    CHECK(record.module_id == "acme.trusted", "recovery callback identifies the module");
    CHECK(record.message.find("plugin disabled after error") != std::string::npos, "recovery callback carries the status");

    // Frame 3: plugin A keeps its state, is rebound to the new context and draws again.
    CHECK(runner.BeginFrame(), "frame 3 begins after recovery");
    CHECK(!runner.FrameCorrupted(), "frame 3 is not corrupted");
    runner.EndFrame();
    clipboard = ReadClipboard();
    CHECK(clipboard.find("recover=1") != std::string::npos, "remaining plugin was rebound without reloading state");
    CHECK(clipboard.find("before_unload=0") != std::string::npos, "remaining plugin was not unloaded during recovery");
    CHECK(clipboard.find("mismatch=0") != std::string::npos, "rebound GImGui matches the recreated host context");

    runner.Shutdown();
    std::remove(second_path.c_str());
}

void TestRunnerTextures()
{
    RegisterFakeBackend();
    SetEnv("DISTIMGUI_TRUSTED_THROW_FRAME", "");
    distimgui::RunnerParams params;
    params.window.width = 320;
    params.window.height = 240;
    params.window.visible = false;
    params.backend = "NULL_TEST";
    distimgui::Runner runner(params);
    CHECK(runner.Initialize(), "Runner initializes for the texture test");
    if (!runner.Initialized())
    {
        return;
    }
    unsigned char bgra[16] = {30, 20, 10, 255, 0, 0, 255, 255, 255, 0, 0, 255, 255, 255, 255, 255};
    std::string error;
    distimgui_texture_id texture = runner.CreateTexture(bgra, 2, 2, DISTIMGUI_TEXTURE_BGRA8, &error);
    CHECK(texture != 0, "Runner creates a BGRA8 texture through the shared host service");
    if (texture != 0)
    {
        const unsigned char updated[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
        CHECK(runner.UpdateTexture(texture, updated, sizeof(updated), &error), "Runner updates the texture with its original format");
        CHECK(!runner.UpdateTexture(texture, updated, 4u, &error), "wrong update byte count is rejected");
        CHECK(runner.BeginFrame(), "texture frame begins");
        runner.DrawImage(texture, 4.0f, 4.0f, 68.0f, 68.0f);
        runner.EndFrame();
        runner.DestroyTexture(texture);
    }
    CHECK(runner.CreateTexture(bgra, 2, 2, 0u, &error) == 0, "unsupported texture format returns an error");
    CHECK(!error.empty(), "texture error explains the failure");
    runner.Shutdown();
}

void TestClangPlugin(const char* clang_plugin_path)
{
    RegisterFakeBackend();
    SetEnv("DISTIMGUI_TRUSTED_THROW_FRAME", "");
    SetEnv("DISTIMGUI_TRUSTED_BAD_ABI", "");
    distimgui::RunnerParams params;
    params.window.width = 320;
    params.window.height = 240;
    params.window.visible = false;
    params.backend = "NULL_TEST";
    distimgui::Runner runner(params);
    CHECK(runner.Initialize(), "Runner initializes for the Clang plugin test");
    std::string error;
    CHECK(runner.LoadPlugin(clang_plugin_path, &error), "Clang-built trusted plugin loads in the GCC host");
    if (!error.empty())
    {
        std::fprintf(stderr, "clang plugin error: %s\n", error.c_str());
    }
    CHECK(runner.PluginCount() == 1, "Clang plugin is loaded");
    CHECK(runner.BeginFrame(), "Clang plugin frame begins");
    CHECK(!runner.FrameCorrupted(), "Clang plugin frame is not corrupted");
    runner.EndFrame();
    std::string clipboard = ReadClipboard();
    CHECK(clipboard.find("after_load=1") != std::string::npos, "Clang plugin hooks ran through the table");
    CHECK(clipboard.find("mismatch=0") != std::string::npos, "Clang plugin private GImGui is bound");
    runner.Shutdown();
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: %s <trusted_probe_plugin> [clang_plugin]\n", argv[0]);
        return 2;
    }
    TestAbiRejections(argv[1]);
    TestRunnerLifecycle(argv[1]);
    TestRunnerTextures();
    if (argc >= 3)
    {
        TestClangPlugin(argv[2]);
    }
    if (g_failures != 0)
    {
        std::fprintf(stderr, "trusted plugin: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("trusted plugin: ok\n");
    return 0;
}
