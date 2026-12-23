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
#include "dist/distimgui_renderer_dx11.h"

#include <d3d11.h>

#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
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
struct RendererApi
{
    int (*init)(void*) = nullptr;
    void (*new_frame)() = nullptr;
    void (*render_draw_data)(ImDrawData*) = nullptr;
    void (*shutdown)() = nullptr;
};

struct PlotApi
{
    int (*init)() = nullptr;
    void (*shutdown)() = nullptr;
    void (*demo)(int) = nullptr;
    const char* (*version)() = nullptr;
};

struct Library
{
    HMODULE handle = nullptr;
    const char* path = nullptr;
};

void* Resolve(HMODULE module, const char* name)
{
    return module != nullptr ? reinterpret_cast<void*>(GetProcAddress(module, name)) : nullptr;
}

bool LoadLibraryChecked(Library& library, const char* path)
{
    library.path = path;
    library.handle = LoadLibraryA(path);
    if (library.handle == nullptr)
    {
        std::fprintf(stderr, "cannot load '%s' (error %lu)\n", path, GetLastError());
        return false;
    }
    return true;
}

void Unload(Library& library)
{
    if (library.handle != nullptr)
    {
        FreeLibrary(library.handle);
        library.handle = nullptr;
        std::printf("unloaded %s\n", library.path);
        std::fflush(stdout);
    }
}

bool LoadRenderer(const char* path, RendererApi& api, Library& library)
{
    if (!LoadLibraryChecked(library, path))
    {
        return false;
    }
    api.init = reinterpret_cast<int (*)(void*)>(Resolve(library.handle, "distimgui_renderer_init"));
    api.new_frame = reinterpret_cast<void (*)()>(Resolve(library.handle, "distimgui_renderer_new_frame"));
    api.render_draw_data = reinterpret_cast<void (*)(ImDrawData*)>(Resolve(library.handle, "distimgui_renderer_render_draw_data"));
    api.shutdown = reinterpret_cast<void (*)()>(Resolve(library.handle, "distimgui_renderer_shutdown"));
    if (!api.init || !api.new_frame || !api.render_draw_data || !api.shutdown)
    {
        std::fprintf(stderr, "'%s' is not a renderer module\n", path);
        Unload(library);
        return false;
    }
    return true;
}

bool LoadPlot(const char* path, PlotApi& api, Library& library)
{
    if (!LoadLibraryChecked(library, path))
    {
        return false;
    }
    api.init = reinterpret_cast<int (*)()>(Resolve(library.handle, "distimgui_implot_init"));
    api.shutdown = reinterpret_cast<void (*)()>(Resolve(library.handle, "distimgui_implot_shutdown"));
    api.demo = reinterpret_cast<void (*)(int)>(Resolve(library.handle, "distimgui_implot_demo"));
    api.version = reinterpret_cast<const char* (*)()>(Resolve(library.handle, "distimgui_implot_version"));
    if (!api.init || !api.shutdown || !api.demo)
    {
        api.init = reinterpret_cast<int (*)()>(Resolve(library.handle, "distimgui_implot3d_init"));
        api.shutdown = reinterpret_cast<void (*)()>(Resolve(library.handle, "distimgui_implot3d_shutdown"));
        api.demo = reinterpret_cast<void (*)(int)>(Resolve(library.handle, "distimgui_implot3d_demo"));
        api.version = reinterpret_cast<const char* (*)()>(Resolve(library.handle, "distimgui_implot3d_version"));
    }
    if (!api.init || !api.shutdown || !api.demo)
    {
        std::fprintf(stderr, "'%s' is not a plot module\n", path);
        Unload(library);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------- two renderers, one window
GLFWwindow* g_window = nullptr;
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

RendererApi g_renderer;
Library g_renderer_library;
Driver g_driver = Driver::OpenGl;
bool g_renderer_ready = false;
bool g_platform_ready = false;

PlotApi g_implot;
Library g_implot_library;
PlotApi g_implot3d;
Library g_implot3d_library;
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
    if (g_renderer_ready && g_renderer.shutdown != nullptr)
    {
        g_renderer.shutdown();
    }
    g_renderer_ready = false;
    Unload(g_renderer_library);
    g_renderer = RendererApi{};
}

bool StartRenderer(Driver driver)
{
    ShutdownRenderer();
    g_driver = driver;
    if (!LoadRenderer(PluginPath(driver), g_renderer, g_renderer_library))
    {
        return false;
    }

    // The GL3 backend resolves its entry points during init; keep the context current.
    if (driver == Driver::OpenGl)
    {
        glfwMakeContextCurrent(g_window);
    }

    // Renderer backends participate in the platform viewport data, so the platform backend is
    // re-initialised together with the renderer; otherwise the main viewport keeps a stale handle.
    if (g_platform_ready)
    {
        distimgui_platform_shutdown();
        g_platform_ready = false;
    }
    if (distimgui_platform_init(g_window, 1) == 0)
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

    if (g_renderer.init(init_parameters) != 0)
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
    if (implot && g_implot_library.handle == nullptr)
    {
        if (!LoadPlot(DISTIMGUI_PLUGIN_IMPLOT, g_implot, g_implot_library) || g_implot.init() != 0)
        {
            return false;
        }
        std::printf("implot loaded: %s\n", g_implot.version != nullptr ? g_implot.version() : "?");
    }
    if (implot3d && g_implot3d_library.handle == nullptr)
    {
        if (!LoadPlot(DISTIMGUI_PLUGIN_IMPLOT3D, g_implot3d, g_implot3d_library) || g_implot3d.init() != 0)
        {
            return false;
        }
        std::printf("implot3d loaded: %s\n", g_implot3d.version != nullptr ? g_implot3d.version() : "?");
    }
    std::fflush(stdout);
    return true;
}

void UnloadPlots()
{
    if (g_implot_library.handle != nullptr)
    {
        g_implot.shutdown();
        Unload(g_implot_library);
        g_implot = PlotApi{};
    }
    if (g_implot3d_library.handle != nullptr)
    {
        g_implot3d.shutdown();
        Unload(g_implot3d_library);
        g_implot3d = PlotApi{};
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
    bool implot_loaded = g_implot_library.handle != nullptr;
    bool implot3d_loaded = g_implot3d_library.handle != nullptr;

    if (ImGui::Checkbox("ImPlot", &implot_loaded))
    {
        if (implot_loaded)
        {
            LoadPlots(true, false);
            g_show_implot = true;
        }
        else if (g_implot_library.handle != nullptr)
        {
            g_implot.shutdown();
            Unload(g_implot_library);
            g_implot = PlotApi{};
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
        else if (g_implot3d_library.handle != nullptr)
        {
            g_implot3d.shutdown();
            Unload(g_implot3d_library);
            g_implot3d = PlotApi{};
            g_show_implot3d = false;
        }
    }

    if (implot_loaded && g_implot.version != nullptr)
    {
        ImGui::Text("implot: %s", g_implot.version());
    }
    if (implot3d_loaded && g_implot3d.version != nullptr)
    {
        ImGui::Text("implot3d: %s", g_implot3d.version());
    }
    ImGui::End();

    if (g_show_implot && g_implot.demo != nullptr)
    {
        g_implot.demo(1);
    }
    if (g_show_implot3d && g_implot3d.demo != nullptr)
    {
        g_implot3d.demo(1);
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

    glfwSetErrorCallback(
        [](int code, const char* description)
        {
            std::fprintf(stderr, "glfw error %d: %s\n", code, description);
        });

    if (glfwInit() == GLFW_FALSE)
    {
        std::fprintf(stderr, "glfwInit failed\n");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (g_smoke)
    {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    }

    g_window = glfwCreateWindow(1400, 900, "distributed_imgui hot swap", nullptr, nullptr);
    if (g_window == nullptr)
    {
        std::fprintf(stderr, "glfwCreateWindow failed\n");
        return 2;
    }
    glfwMakeContextCurrent(g_window);
    glfwSwapInterval(1);
    g_native_window = glfwGetWin32Window(g_window);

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

    if (distimgui_platform_init(g_window, 1) != 0)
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
        glfwPollEvents();
        if (glfwWindowShouldClose(g_window) == GLFW_TRUE)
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
            glfwMakeContextCurrent(g_window);
        }

        distimgui_platform_new_frame();
        if (g_renderer_ready)
        {
            g_renderer.new_frame();
        }
        ImGui::NewFrame();
        DrawUi();
        ImGui::Render();

        if (g_renderer_ready)
        {
            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(g_window, &width, &height);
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
                g_renderer.render_draw_data(ImGui::GetDrawData());
            }

            if (g_driver == Driver::OpenGl)
            {
                glfwSwapBuffers(g_window);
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
    glfwDestroyWindow(g_window);
    glfwTerminate();
    return 0;
}
