// Display module: Win32 window + Direct3D 11 device, swap chain, platform backend and renderer all
// inside one binary. The application sees only dist/distimgui_display.h (ADR 0010).

#include "dist/distimgui_display.h"

#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_renderer_dx11.h"

#include "imgui.h"

#include <windows.h>

#include <d3d11.h>

struct distimgui_display
{
    bool open;
    bool viewports;
    bool should_close;
};

namespace
{
HWND g_hwnd = nullptr;
ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_device_context = nullptr;
IDXGISwapChain* g_swap_chain = nullptr;
ID3D11RenderTargetView* g_render_target = nullptr;
bool g_initialised = false;

LRESULT WINAPI WndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (distimgui_platform_handle_message(hwnd, message, static_cast<uintptr_t>(wparam),
                                          static_cast<intptr_t>(lparam)) != 0)
    {
        return 1;
    }

    switch (message)
    {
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

bool CreateWindowAndDevice(const distimgui_display_desc* description)
{
    SetProcessDPIAware();

    WNDCLASSEXW window_class = {};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_CLASSDC;
    window_class.lpfnWndProc = WndProc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.lpszClassName = L"distimgui_display_dx11";
    if (RegisterClassExW(&window_class) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        return false;
    }

    const int width = description != nullptr && description->width > 0 ? description->width : 1280;
    const int height = description != nullptr && description->height > 0 ? description->height : 720;
    const wchar_t* title = L"distributed_imgui display";
    if (description != nullptr && description->title != nullptr)
    {
        title = L"distributed_imgui display"; // wide/UTF-8 conversion kept out of this module
    }

    g_hwnd = CreateWindowW(window_class.lpszClassName, title, WS_OVERLAPPEDWINDOW, 60, 60, width, height, nullptr,
                           nullptr, window_class.hInstance, nullptr);
    if (g_hwnd == nullptr)
    {
        return false;
    }
    if (description == nullptr || description->visible != 0)
    {
        ShowWindow(g_hwnd, SW_SHOWDEFAULT);
        UpdateWindow(g_hwnd);
    }

    DXGI_SWAP_CHAIN_DESC swap_desc = {};
    swap_desc.BufferCount = 2;
    swap_desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swap_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_desc.OutputWindow = g_hwnd;
    swap_desc.SampleDesc.Count = 1;
    swap_desc.Windowed = TRUE;
    swap_desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL obtained = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
                                             D3D11_SDK_VERSION, &swap_desc, &g_swap_chain, &g_device, &obtained,
                                             &g_device_context)))
    {
        return false;
    }

    ID3D11Texture2D* back_buffer = nullptr;
    if (FAILED(g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer))) || back_buffer == nullptr)
    {
        return false;
    }
    const HRESULT view_result = g_device->CreateRenderTargetView(back_buffer, nullptr, &g_render_target);
    back_buffer->Release();
    return SUCCEEDED(view_result);
}

void DestroyWindowAndDevice()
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
    if (g_hwnd != nullptr)
    {
        DestroyWindow(g_hwnd);
        g_hwnd = nullptr;
    }
    UnregisterClassW(L"distimgui_display_dx11", GetModuleHandleW(nullptr));
}

void ClientSize(int* width, int* height)
{
    RECT client = {};
    if (g_hwnd != nullptr && GetClientRect(g_hwnd, &client) != 0)
    {
        *width = client.right - client.left;
        *height = client.bottom - client.top;
    }
    else
    {
        *width = 0;
        *height = 0;
    }
}
} // namespace

extern "C" int distimgui_display_create(const distimgui_display_desc* description, distimgui_display** out_display)
{
    if (out_display == nullptr)
    {
        return 1;
    }
    *out_display = nullptr;
    if (g_initialised)
    {
        return 2;
    }

    if (!CreateWindowAndDevice(description))
    {
        DestroyWindowAndDevice();
        return 3;
    }

    ImGuiIO& io = ImGui::GetIO();
    if (description != nullptr && description->viewports != 0)
    {
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    }

    if (distimgui_platform_init(g_hwnd, 1) != 0)
    {
        DestroyWindowAndDevice();
        return 4;
    }

    distimgui_dx11_init renderer_params = {};
    renderer_params.device = g_device;
    renderer_params.device_context = g_device_context;
    if (distimgui_renderer_init(&renderer_params) != 0)
    {
        distimgui_platform_shutdown();
        DestroyWindowAndDevice();
        return 5;
    }

    distimgui_display* display = new distimgui_display();
    display->open = true;
    display->viewports = description != nullptr && description->viewports != 0;
    display->should_close = false;
    g_initialised = true;
    *out_display = display;
    return 0;
}

extern "C" int distimgui_display_new_frame(distimgui_display* display)
{
    if (display == nullptr || !display->open)
    {
        return 1;
    }

    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
        if (message.message == WM_QUIT)
        {
            display->should_close = true;
        }
    }
    if (display->should_close || IsWindow(g_hwnd) == 0)
    {
        return 1;
    }

    distimgui_platform_new_frame();
    distimgui_renderer_new_frame();

    int width = 0;
    int height = 0;
    ClientSize(&width, &height);
    if (width > 0 && height > 0)
    {
        ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    }
    return 0;
}

extern "C" void distimgui_display_present(distimgui_display* display)
{
    if (display == nullptr || !display->open)
    {
        return;
    }

    int width = 0;
    int height = 0;
    ClientSize(&width, &height);
    if (width <= 0 || height <= 0 || g_render_target == nullptr)
    {
        return;
    }

    const float clear_color[4] = {0.08f, 0.08f, 0.10f, 1.0f};
    g_device_context->OMSetRenderTargets(1, &g_render_target, nullptr);
    g_device_context->ClearRenderTargetView(g_render_target, clear_color);
    distimgui_renderer_render_draw_data(ImGui::GetDrawData());

    if (display->viewports)
    {
        distimgui_platform_update_windows();
    }
    g_swap_chain->Present(1, 0);
}

extern "C" void distimgui_display_size(const distimgui_display* display, int* width, int* height)
{
    if (display == nullptr || !display->open)
    {
        if (width != nullptr)
        {
            *width = 0;
        }
        if (height != nullptr)
        {
            *height = 0;
        }
        return;
    }
    ClientSize(width, height);
}

extern "C" int distimgui_display_run(distimgui_display* display, distimgui_ui_frame frame, void* user)
{
    if (display == nullptr || !display->open)
    {
        return 1;
    }
    while (distimgui_display_new_frame(display) == 0)
    {
        ImGui::NewFrame();
        if (frame != nullptr)
        {
            frame(user);
        }
        ImGui::Render();
        distimgui_display_present(display);
    }
    return 0;
}

extern "C" void distimgui_display_destroy(distimgui_display* display)
{
    if (display == nullptr)
    {
        return;
    }
    if (display->open)
    {
        distimgui_renderer_shutdown();
        distimgui_platform_shutdown();
        DestroyWindowAndDevice();
        display->open = false;
        g_initialised = false;
    }
    delete display;
}
