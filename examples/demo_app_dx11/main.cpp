// Direct3D 11 + Win32 demo application.
//
// Built for the variants that use the Win32 platform module and the DX11 renderer module. It uses
// only the public surface (imgui.h + dist/*), so it works the same when the modules are static
// archives or separate DLLs.
//
// Environment switches (same as the GLFW demo):
//   DISTIMGUI_DEMO_SHOW_PLOTS=1        open the ImPlot / ImPlot3D windows
//   DISTIMGUI_DEMO_CAPTURE=<file.ppm>  write a framebuffer screenshot and exit
//   DISTIMGUI_DEMO_CAPTURE_FRAME=N     frame to capture (default 60)

#include "imgui.h"

#include "dist/distimgui_fonts.h"
#include "dist/distimgui_implot.h"
#include "dist/distimgui_implot3d.h"
#include "dist/distimgui_module.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_renderer_dx11.h"

#include <d3d11.h>
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <vector>

#ifndef DISTIMGUI_DEMO_VARIANT
#define DISTIMGUI_DEMO_VARIANT "unknown"
#endif

namespace
{
ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_device_context = nullptr;
IDXGISwapChain* g_swap_chain = nullptr;
ID3D11RenderTargetView* g_render_target = nullptr;
bool g_swap_chain_occluded = false;

bool CreateDeviceD3D(HWND hwnd)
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
    if (FAILED(g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer))))
    {
        return false;
    }
    const HRESULT view_result = g_device->CreateRenderTargetView(back_buffer, nullptr, &g_render_target);
    back_buffer->Release();
    return SUCCEEDED(view_result);
}

void CleanupDeviceD3D()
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

void CreateRenderTarget()
{
    ID3D11Texture2D* back_buffer = nullptr;
    g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
    if (back_buffer != nullptr)
    {
        g_device->CreateRenderTargetView(back_buffer, nullptr, &g_render_target);
        back_buffer->Release();
    }
}

void CleanupRenderTarget()
{
    if (g_render_target != nullptr)
    {
        g_render_target->Release();
        g_render_target = nullptr;
    }
}

LRESULT WINAPI WndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (distimgui_platform_handle_message(hwnd, message, static_cast<uintptr_t>(wparam), static_cast<intptr_t>(lparam)) != 0)
    {
        return 1;
    }

    switch (message)
    {
        case WM_SIZE:
            if (wparam == SIZE_MINIMIZED)
            {
                return 0;
            }
            if (g_device != nullptr && wparam != SIZE_MINIMIZED)
            {
                CleanupRenderTarget();
                g_swap_chain->ResizeBuffers(0, static_cast<UINT>(LOWORD(lparam)), static_cast<UINT>(HIWORD(lparam)), DXGI_FORMAT_UNKNOWN, 0);
                CreateRenderTarget();
            }
            return 0;
        case WM_SYSCOMMAND:
            if ((wparam & 0xFFF0) == SC_KEYMENU)
            {
                return 0;
            }
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

bool SaveBackBufferPpm(const char* path, ID3D11Texture2D* back_buffer, int width, int height)
{
    D3D11_TEXTURE2D_DESC description = {};
    back_buffer->GetDesc(&description);
    description.Usage = D3D11_USAGE_STAGING;
    description.BindFlags = 0;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    description.MiscFlags = 0;

    ID3D11Texture2D* staging = nullptr;
    if (FAILED(g_device->CreateTexture2D(&description, nullptr, &staging)))
    {
        return false;
    }
    g_device_context->CopyResource(staging, back_buffer);

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (FAILED(g_device_context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped)))
    {
        staging->Release();
        return false;
    }

    std::FILE* file = std::fopen(path, "wb");
    if (file == nullptr)
    {
        g_device_context->Unmap(staging, 0);
        staging->Release();
        return false;
    }
    std::fprintf(file, "P6\n%d %d\n255\n", width, height);
    const unsigned char* base = static_cast<const unsigned char*>(mapped.pData);
    std::vector<unsigned char> row(static_cast<size_t>(width) * 3u);
    for (int y = 0; y < height; y++)
    {
        const unsigned char* source = base + static_cast<size_t>(y) * mapped.RowPitch;
        for (int x = 0; x < width; x++)
        {
            row[static_cast<size_t>(x) * 3u + 0] = source[x * 4 + 0];
            row[static_cast<size_t>(x) * 3u + 1] = source[x * 4 + 1];
            row[static_cast<size_t>(x) * 3u + 2] = source[x * 4 + 2];
        }
        std::fwrite(row.data(), 1, row.size(), file);
    }
    std::fclose(file);
    g_device_context->Unmap(staging, 0);
    staging->Release();
    return true;
}
}  // namespace

int main()
{
    std::printf("variant: %s (Win32 + Direct3D 11)\n", DISTIMGUI_DEMO_VARIANT);

    SetProcessDPIAware();

    WNDCLASSEXW window_class = {};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_CLASSDC;
    window_class.lpfnWndProc = WndProc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.lpszClassName = L"distimgui_dx11";
    RegisterClassExW(&window_class);

    HWND hwnd = CreateWindowW(window_class.lpszClassName,
                              L"distributed_imgui demo (DX11)",
                              WS_OVERLAPPEDWINDOW,
                              80,
                              80,
                              1400,
                              900,
                              nullptr,
                              nullptr,
                              window_class.hInstance,
                              nullptr);
    if (hwnd == nullptr)
    {
        std::fprintf(stderr, "CreateWindow failed\n");
        return 1;
    }
    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        UnregisterClassW(window_class.lpszClassName, window_class.hInstance);
        return 1;
    }

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    const char* viewports_env = std::getenv("DISTIMGUI_DEMO_VIEWPORTS");
    if (viewports_env == nullptr || std::atoi(viewports_env) != 0)
    {
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    }

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "font module failed\n");
        return 1;
    }
    io.Fonts->AddFontDefault();

    if (distimgui_platform_init(hwnd, 1) != 0)
    {
        std::fprintf(stderr, "win32 platform module failed\n");
        return 1;
    }

    distimgui_dx11_init renderer_params = {};
    renderer_params.device = g_device;
    renderer_params.device_context = g_device_context;
    if (distimgui_renderer_init(&renderer_params) != 0)
    {
        std::fprintf(stderr, "dx11 renderer module failed\n");
        return 1;
    }

    const bool have_implot = distimgui_implot_init() == 0;
    const bool have_implot3d = distimgui_implot3d_init() == 0;
    bool show_implot = false;
    bool show_implot3d = false;
    if (std::getenv("DISTIMGUI_DEMO_SHOW_PLOTS") != nullptr)
    {
        show_implot = true;
        show_implot3d = true;
    }

    const char* capture_path = std::getenv("DISTIMGUI_DEMO_CAPTURE");
    int capture_frame = 60;
    if (const char* capture_frame_env = std::getenv("DISTIMGUI_DEMO_CAPTURE_FRAME"))
    {
        capture_frame = std::atoi(capture_frame_env);
    }

    bool running = true;
    int frame = 0;

    while (running)
    {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
            if (message.message == WM_QUIT)
            {
                running = false;
            }
        }
        if (!running)
        {
            break;
        }
        if (g_swap_chain_occluded)
        {
            Sleep(10);
            continue;
        }

        distimgui_platform_new_frame();
        distimgui_renderer_new_frame();
        ImGui::NewFrame();

        ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
        ImGui::ShowDemoWindow();

        ImGui::Begin("variant");
        ImGui::Text("variant   : %s", DISTIMGUI_DEMO_VARIANT);
        ImGui::Text("backend   : Win32 + Direct3D 11");
        ImGui::Text("abi hash  : %s", distimgui_abi_hash());
        ImGui::Text("frame     : %d", frame);
        ImGui::Text("fps       : %.1f", io.Framerate);
        if (have_implot)
        {
            ImGui::Checkbox("ImPlot demo", &show_implot);
        }
        if (have_implot3d)
        {
            ImGui::Checkbox("ImPlot3D demo", &show_implot3d);
        }
        ImGui::End();

        distimgui_implot_demo(show_implot ? 1 : 0);
        distimgui_implot3d_demo(show_implot3d ? 1 : 0);

        ImGui::Render();

        const float clear_color[4] = {0.08f, 0.08f, 0.10f, 1.0f};
        g_device_context->OMSetRenderTargets(1, &g_render_target, nullptr);
        g_device_context->ClearRenderTargetView(g_render_target, clear_color);
        distimgui_renderer_render_draw_data(ImGui::GetDrawData());

        if (capture_path != nullptr && frame == capture_frame)
        {
            ID3D11Texture2D* back_buffer = nullptr;
            if (SUCCEEDED(g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer))) && back_buffer != nullptr)
            {
                const bool saved =
                    SaveBackBufferPpm(capture_path, back_buffer, static_cast<int>(io.DisplaySize.x), static_cast<int>(io.DisplaySize.y));
                back_buffer->Release();
                std::fprintf(saved ? stderr : stderr, saved ? "framebuffer captured: %s\n" : "framebuffer capture failed\n", capture_path);
            }
            running = false;
        }

        distimgui_platform_update_windows();
        g_swap_chain->Present(1, 0);
        frame++;
    }

    distimgui_implot3d_shutdown();
    distimgui_implot_shutdown();
    distimgui_renderer_shutdown();
    distimgui_platform_shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    DestroyWindow(hwnd);
    UnregisterClassW(window_class.lpszClassName, window_class.hInstance);
    return 0;
}
