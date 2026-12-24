// The "ultimate" hot-swap test.
//
// One GLFW window, one Dear ImGui context, the runtime linked statically. The renderer and the plot
// libraries are plugins that are loaded, used and unloaded while the application is running:
//
//   - combobox to pick OpenGL or Direct3D 11, plus a Reload button that reinitialises the chosen
//     backend in place (both render into the same native window);
//   - checkboxes to load/unload ImPlot and ImPlot3D together with their demo windows.
//
// Run with DISTIMGUI_SWITCH_SMOKE=1 for an automated pass: GL frames, switch to DX11, DX11 frames,
// switch back, load/render/unload both plot modules, exit with 0 if every step succeeded.

#include "imgui.h"

#include "dist/distimgui_demo.h"
#include "dist/distimgui_fonts.h"
#include "dist/distimgui_module.h"
#include "dist/distimgui_platform.h"
#include "loader/distimgui_loader.h"
#include "dist/distimgui_renderer_dx11.h"

#include <d3d11.h>
#include <windows.h>

#include <GL/gl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef DISTIMGUI_PLUGIN_RENDERER_GL3
#define DISTIMGUI_PLUGIN_RENDERER_GL3 "libimgui_renderer_gl3.dll"
#endif
#ifndef DISTIMGUI_PLUGIN_RENDERER_DX11
#define DISTIMGUI_PLUGIN_RENDERER_DX11 "libimgui_renderer_dx11.dll"
#endif
#ifndef DISTIMGUI_PLUGIN_IMPLOT
#define DISTIMGUI_PLUGIN_IMPLOT "libimgui_ext_implot.dll"
#endif
#ifndef DISTIMGUI_PLUGIN_IMPLOT3D
#define DISTIMGUI_PLUGIN_IMPLOT3D "libimgui_ext_implot3d.dll"
#endif

namespace
{
// ---------------------------------------------------------------- two renderers, one window
HWND g_native_window = nullptr;

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_device_context = nullptr;
IDXGISwapChain* g_swap_chain = nullptr;
ID3D11RenderTargetView* g_render_target = nullptr;

bool CreateDirect3D(HWND hwnd)
{
    DXGI_SWAP_CHAIN_DESC description = {};
    description.BufferCount = 2;
    description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.OutputWindow = hwnd;
    description.SampleDesc.Count = 1;
    description.Windowed = TRUE;
    description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL obtained = D3D_FEATURE_LEVEL_11_0;
    const HRESULT result = D3D11CreateDeviceAndSwapChain(nullptr,
                                                         D3D_DRIVER_TYPE_HARDWARE,
                                                         nullptr,
                                                         0,
                                                         levels,
                                                         2,
                                                         D3D11_SDK_VERSION,
                                                         &description,
                                                         &g_swap_chain,
                                                         &g_device,
                                                         &obtained,
                                                         &g_device_context);
    if (FAILED(result))
    {
        std::fprintf(stderr, "D3D11CreateDeviceAndSwapChain failed: 0x%08lx\n", static_cast<unsigned long>(result));
        return false;
    }

    ID3D11Texture2D* back_buffer = nullptr;
    if (SUCCEEDED(g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer))) && back_buffer != nullptr)
    {
        g_device->CreateRenderTargetView(back_buffer, nullptr, &g_render_target);
        back_buffer->Release();
    }
    return true;
}

void DestroyDirect3D()
{
    if (g_render_target != nullptr)
    {
        g_render_target->Release();
        g_render_target = nullptr;
    }
    if (g_swap_chain != nullptr)
    {
        g_swap_chain->Release();
        g_swap_chain = nullptr;
    }
    if (g_device_context != nullptr)
    {
        g_device_context->Release();
        g_device_context = nullptr;
    }
    if (g_device != nullptr)
    {
        g_device->Release();
        g_device = nullptr;
    }
}

// ---------------------------------------------------------------- application state
enum class Driver
{
    OpenGl = 0,
    Direct3D11 = 1,
};

distimgui_renderer_handle* g_renderer = nullptr;
Driver g_driver = Driver::OpenGl;
bool g_renderer_ready = false;
bool g_platform_ready = false;

distimgui_plot* g_implot = nullptr;
distimgui_plot* g_implot3d = nullptr;
bool g_show_implot = false;
bool g_show_implot3d = false;

bool g_smoke = false;
bool g_running = true;
int g_frame = 0;

const char* PluginPath(Driver driver)
{
    return driver == Driver::OpenGl ? DISTIMGUI_PLUGIN_RENDERER_GL3 : DISTIMGUI_PLUGIN_RENDERER_DX11;
}

void ShutdownRenderer()
{
    if (g_renderer != nullptr)
    {
        if (g_renderer_ready)
        {
            distimgui_loader_renderer_shutdown(g_renderer);
        }
        distimgui_loader_renderer_close(g_renderer);
        g_renderer = nullptr;
    }
    g_renderer_ready = false;
}

bool StartRenderer(Driver driver)
{
    ShutdownRenderer();
    g_driver = driver;

    // One helper call instead of LoadLibrary + four GetProcAddress (ADR 0009).
    g_renderer = distimgui_loader_renderer_open(PluginPath(driver));
    if (g_renderer == nullptr)
    {
        std::fprintf(stderr, "renderer module: %s\n", distimgui_loader_error());
        return false;
    }

    // The GL3 backend resolves its entry points during init; keep the context current.
    if (driver == Driver::OpenGl)
    {
        distimgui_platform_make_context_current();
    }

    // Renderer backends participate in the platform viewport data, so the platform backend is
    // re-initialised together with the renderer; otherwise the main viewport keeps a stale handle.
    if (g_platform_ready)
    {
        distimgui_platform_shutdown();
        g_platform_ready = false;
    }
    if (distimgui_platform_init(nullptr, 1) == 0)
    {
        g_platform_ready = true;
    }

    distimgui_dx11_init parameters = {};
    void* init_parameters = nullptr;
    if (driver == Driver::Direct3D11)
    {
        parameters.device = g_device;
        parameters.device_context = g_device_context;
        init_parameters = &parameters;
    }

    if (distimgui_loader_renderer_init(g_renderer, init_parameters) != 0)
    {
        std::fprintf(stderr, "renderer init failed for %s\n", PluginPath(driver));
        ShutdownRenderer();
        return false;
    }
    g_renderer_ready = true;
    std::printf("renderer: %s\n", driver == Driver::OpenGl ? "OpenGL" : "Direct3D 11");
    std::fflush(stdout);
    return true;
}

bool LoadPlots(bool implot, bool implot3d)
{
    if (implot && g_implot == nullptr)
    {
        g_implot = distimgui_loader_plot_open(DISTIMGUI_PLUGIN_IMPLOT);
        if (g_implot == nullptr || distimgui_loader_plot_init(g_implot) != 0)
        {
            std::fprintf(stderr, "implot: %s\n", distimgui_loader_error());
            return false;
        }
        std::printf("%s loaded: %s\n", distimgui_loader_plot_kind(g_implot), distimgui_loader_plot_version(g_implot));
    }
    if (implot3d && g_implot3d == nullptr)
    {
        g_implot3d = distimgui_loader_plot_open(DISTIMGUI_PLUGIN_IMPLOT3D);
        if (g_implot3d == nullptr || distimgui_loader_plot_init(g_implot3d) != 0)
        {
            std::fprintf(stderr, "implot3d: %s\n", distimgui_loader_error());
            return false;
        }
        std::printf("%s loaded: %s\n", distimgui_loader_plot_kind(g_implot3d), distimgui_loader_plot_version(g_implot3d));
    }
    std::fflush(stdout);
    return true;
}

void UnloadPlots()
{
    if (g_implot != nullptr)
    {
        distimgui_loader_plot_shutdown(g_implot);
        distimgui_loader_plot_close(g_implot);
        g_implot = nullptr;
    }
    if (g_implot3d != nullptr)
    {
        distimgui_loader_plot_shutdown(g_implot3d);
        distimgui_loader_plot_close(g_implot3d);
        g_implot3d = nullptr;
    }
    g_show_implot = false;
    g_show_implot3d = false;
}

void DrawUi()
{
    ImGui::Begin("hot swap");
    ImGui::Text("abi: %s", distimgui_abi_hash());
    ImGui::Text("frame: %d", g_frame);

    const char* drivers[] = {"OpenGL", "Direct3D 11"};
    int current = static_cast<int>(g_driver);
    if (ImGui::Combo("driver", &current, drivers, 2))
    {
        g_driver = static_cast<Driver>(current);
    }
    ImGui::SameLine();
    if (ImGui::Button("Reload"))
    {
        StartRenderer(g_driver);
    }

    ImGui::Separator();
    bool implot_loaded = g_implot != nullptr;
    bool implot3d_loaded = g_implot3d != nullptr;

    if (ImGui::Checkbox("ImPlot", &implot_loaded))
    {
        if (implot_loaded)
        {
            LoadPlots(true, false);
            g_show_implot = true;
        }
        else if (g_implot != nullptr)
        {
            distimgui_loader_plot_shutdown(g_implot);
            distimgui_loader_plot_close(g_implot);
            g_implot = nullptr;
            g_show_implot = false;
        }
    }
    if (ImGui::Checkbox("ImPlot3D", &implot3d_loaded))
    {
        if (implot3d_loaded)
        {
            LoadPlots(false, true);
            g_show_implot3d = true;
        }
        else if (g_implot3d != nullptr)
        {
            distimgui_loader_plot_shutdown(g_implot3d);
            distimgui_loader_plot_close(g_implot3d);
            g_implot3d = nullptr;
            g_show_implot3d = false;
        }
    }

    if (implot_loaded)
    {
        ImGui::Text("%s: %s", distimgui_loader_plot_kind(g_implot), distimgui_loader_plot_version(g_implot));
    }
    if (implot3d_loaded)
    {
        ImGui::Text("%s: %s", distimgui_loader_plot_kind(g_implot3d), distimgui_loader_plot_version(g_implot3d));
    }
    ImGui::End();

    if (g_show_implot && g_implot != nullptr)
    {
        distimgui_loader_plot_demo(g_implot, 1);
    }
    if (g_show_implot3d && g_implot3d != nullptr)
    {
        distimgui_loader_plot_demo(g_implot3d, 1);
    }
}

// Scripted sequence for CI: every step must succeed, otherwise the process exits non-zero.
bool RunSmokeStep()
{
    switch (g_frame)
    {
        case 5:
            if (!StartRenderer(Driver::Direct3D11))
            {
                return false;
            }
            break;
        case 15:
            if (!StartRenderer(Driver::OpenGl))
            {
                return false;
            }
            break;
        case 25:
            if (!LoadPlots(true, true))
            {
                return false;
            }
            g_show_implot = true;
            g_show_implot3d = true;
            break;
        case 35:
            UnloadPlots();
            std::printf("switch demo: ok\n");
            std::fflush(stdout);
            g_running = false;
            break;
        default:
            break;
    }
    return true;
}
}  // namespace

int main()
{
    g_smoke = std::getenv("DISTIMGUI_SWITCH_SMOKE") != nullptr;
    std::printf("switch demo: %s\n", g_smoke ? "smoke mode" : "interactive");
    std::fflush(stdout);

    // The window belongs to the platform module (ADR 0008): the application only asks for it.
    distimgui_window_desc window_description = {};
    window_description.width = 1400;
    window_description.height = 900;
    window_description.title = "distributed_imgui hot swap";
    window_description.create_gl_context = 1;
    window_description.visible = g_smoke ? 0 : 1;
    if (distimgui_platform_window_create(&window_description) != 0)
    {
        std::fprintf(stderr, "platform module could not create a window\n");
        return 1;
    }
    g_native_window = static_cast<HWND>(distimgui_platform_native_handle());

    if (!CreateDirect3D(g_native_window))
    {
        std::fprintf(stderr, "cannot create the Direct3D 11 device\n");
        return 3;
    }

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "font module failed\n");
        return 4;
    }
    io.Fonts->AddFontDefault();

    if (distimgui_platform_init(nullptr, 1) != 0)
    {
        std::fprintf(stderr, "glfw platform module failed\n");
        return 5;
    }
    g_platform_ready = true;

    if (!StartRenderer(Driver::OpenGl))
    {
        return 6;
    }

    while (g_running)
    {
        if (distimgui_platform_poll_events() != 0)
        {
            break;
        }

        if (g_smoke && !RunSmokeStep())
        {
            std::fprintf(stderr, "smoke step failed at frame %d\n", g_frame);
            return 7;
        }

        if (g_driver == Driver::OpenGl)
        {
            distimgui_platform_make_context_current();
        }

        distimgui_platform_new_frame();
        if (g_renderer_ready)
        {
            distimgui_loader_renderer_new_frame(g_renderer);
        }
        ImGui::NewFrame();
        DrawUi();
        ImGui::Render();

        if (g_renderer_ready)
        {
            int width = 0;
            int height = 0;
            distimgui_platform_get_framebuffer_size(&width, &height);
            if (width > 0 && height > 0)
            {
                if (g_driver == Driver::OpenGl)
                {
                    glViewport(0, 0, width, height);
                    glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
                    glClear(GL_COLOR_BUFFER_BIT);
                }
                else if (g_device_context != nullptr && g_render_target != nullptr)
                {
                    const float clear_color[4] = {0.08f, 0.08f, 0.10f, 1.0f};
                    g_device_context->OMSetRenderTargets(1, &g_render_target, nullptr);
                    g_device_context->ClearRenderTargetView(g_render_target, clear_color);
                }
                distimgui_loader_renderer_render_draw_data(g_renderer, ImGui::GetDrawData());
            }

            if (g_driver == Driver::OpenGl)
            {
                distimgui_platform_swap_buffers();
            }
            else if (g_swap_chain != nullptr)
            {
                g_swap_chain->Present(1, 0);
            }
        }
        g_frame++;
    }

    ShutdownRenderer();
    UnloadPlots();
    distimgui_platform_shutdown();
    ImGui::DestroyContext();
    DestroyDirect3D();
    distimgui_platform_window_destroy();
    return 0;
}
