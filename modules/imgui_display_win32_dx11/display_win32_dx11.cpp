// Display module: Win32 window + Direct3D 11 device, swap chain, platform backend and renderer all
// inside one binary. The application sees only dist/distimgui_display.h (ADR 0010).

#include "imgui.h"

#include "backends/imgui_impl_win32.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_renderer_dx11.h"
#include "dist/distimgui_screenshot.h"

#include <d3d11.h>
#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

struct distimgui_display
{
    bool open;
    bool viewports;
    bool should_close;
    bool screenshot_requested = false;
    std::string screenshot_path;
    std::vector<unsigned char> last_screenshot;
    int last_width = 0;
    int last_height = 0;
};

namespace
{
HWND g_hwnd = nullptr;
ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_device_context = nullptr;
IDXGISwapChain* g_swap_chain = nullptr;
ID3D11RenderTargetView* g_render_target = nullptr;
int g_back_width = 0;
int g_back_height = 0;
bool g_initialised = false;
bool g_destroying_window = false;

LRESULT WINAPI WndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (distimgui_platform_handle_message(hwnd, message, static_cast<uintptr_t>(wparam), static_cast<intptr_t>(lparam)) != 0)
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
            if (!g_destroying_window)
            {
                PostQuitMessage(0);
            }
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

bool CreateWindowAndDevice(const distimgui_display_desc* description)
{
    // Per-monitor DPI awareness (same as the GLFW backend) so the client rectangle and mouse
    // coordinates stay in one coordinate space on HiDPI displays.
    ImGui_ImplWin32_EnableDpiAwareness();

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
    std::wstring title = L"distributed_imgui display";
    if (description != nullptr && description->title != nullptr && description->title[0] != '\0')
    {
        const int length = MultiByteToWideChar(CP_UTF8, 0, description->title, -1, nullptr, 0);
        if (length > 0)
        {
            title.resize(static_cast<std::size_t>(length - 1));
            MultiByteToWideChar(CP_UTF8, 0, description->title, -1, title.data(), length);
        }
    }

    g_hwnd = CreateWindowW(
        window_class.lpszClassName, title.c_str(), WS_OVERLAPPEDWINDOW, 60, 60, width, height, nullptr, nullptr, window_class.hInstance, nullptr);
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
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr,
                                             D3D_DRIVER_TYPE_HARDWARE,
                                             nullptr,
                                             0,
                                             levels,
                                             2,
                                             D3D11_SDK_VERSION,
                                             &swap_desc,
                                             &g_swap_chain,
                                             &g_device,
                                             &obtained,
                                             &g_device_context)))
    {
        return false;
    }

    ID3D11Texture2D* back_buffer = nullptr;
    if (FAILED(g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer))) || back_buffer == nullptr)
    {
        return false;
    }
    D3D11_TEXTURE2D_DESC back_desc = {};
    back_buffer->GetDesc(&back_desc);
    const HRESULT view_result = g_device->CreateRenderTargetView(back_buffer, nullptr, &g_render_target);
    back_buffer->Release();
    if (SUCCEEDED(view_result))
    {
        g_back_width = static_cast<int>(back_desc.Width);
        g_back_height = static_cast<int>(back_desc.Height);
    }
    return SUCCEEDED(view_result);
}

// Keeps the DXGI swap chain and its render target in sync with the client area after resizes or
// fullscreen/windowed switches. Without ResizeBuffers the back buffer keeps its old size, which
// stretches the image and breaks the match between rendered widgets and mouse coordinates.
bool EnsureSwapChainSize(int width, int height)
{
    if (g_swap_chain == nullptr || g_device == nullptr || g_device_context == nullptr || width <= 0 || height <= 0)
    {
        return false;
    }
    if (g_render_target != nullptr && width == g_back_width && height == g_back_height)
    {
        return true;
    }
    if (g_render_target != nullptr)
    {
        g_render_target->Release();
        g_render_target = nullptr;
    }
    g_device_context->OMSetRenderTargets(0, nullptr, nullptr);
    g_device_context->Flush();
    if (FAILED(g_swap_chain->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_UNKNOWN, 0)))
    {
        return false;
    }
    ID3D11Texture2D* back_buffer = nullptr;
    if (FAILED(g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer))) || back_buffer == nullptr)
    {
        return false;
    }
    D3D11_TEXTURE2D_DESC back_desc = {};
    back_buffer->GetDesc(&back_desc);
    const HRESULT view_result = g_device->CreateRenderTargetView(back_buffer, nullptr, &g_render_target);
    back_buffer->Release();
    if (FAILED(view_result))
    {
        g_render_target = nullptr;
        return false;
    }
    g_back_width = static_cast<int>(back_desc.Width);
    g_back_height = static_cast<int>(back_desc.Height);
    return true;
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
        g_destroying_window = true;
        DestroyWindow(g_hwnd);
        g_destroying_window = false;
        g_hwnd = nullptr;
    }
    g_back_width = 0;
    g_back_height = 0;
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
}  // namespace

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

    int resize_width = 0;
    int resize_height = 0;
    ClientSize(&resize_width, &resize_height);
    if (resize_width > 0 && resize_height > 0)
    {
        EnsureSwapChainSize(resize_width, resize_height);
    }

    distimgui_platform_new_frame();
    distimgui_renderer_new_frame();
    // ImGui_ImplWin32_NewFrame() sets DisplaySize from the client rectangle in the same pixel
    // space as mouse messages.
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
    if (width <= 0 || height <= 0)
    {
        return;
    }
    EnsureSwapChainSize(width, height);
    if (g_render_target == nullptr)
    {
        return;
    }

    const float clear_color[4] = {0.08f, 0.08f, 0.10f, 1.0f};
    g_device_context->OMSetRenderTargets(1, &g_render_target, nullptr);
    g_device_context->ClearRenderTargetView(g_render_target, clear_color);
    distimgui_renderer_render_draw_data(ImGui::GetDrawData());

    if (display->screenshot_requested)
    {
        ID3D11Texture2D* back_buffer = nullptr;
        if (SUCCEEDED(g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer))) && back_buffer != nullptr)
        {
            D3D11_TEXTURE2D_DESC desc = {};
            back_buffer->GetDesc(&desc);
            desc.Usage = D3D11_USAGE_STAGING;
            desc.BindFlags = 0;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            desc.MiscFlags = 0;
            ID3D11Texture2D* staging = nullptr;
            if (SUCCEEDED(g_device->CreateTexture2D(&desc, nullptr, &staging)) && staging != nullptr)
            {
                g_device_context->CopyResource(staging, back_buffer);
                D3D11_MAPPED_SUBRESOURCE mapped = {};
                if (SUCCEEDED(g_device_context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped)) && mapped.pData != nullptr)
                {
                    const int s_width = static_cast<int>(desc.Width);
                    const int s_height = static_cast<int>(desc.Height);
                    const std::size_t row = static_cast<std::size_t>(s_width) * 4u;
                    display->last_screenshot.resize(row * static_cast<std::size_t>(s_height));
                    for (int y = 0; y < s_height; y++)
                    {
                        std::memcpy(display->last_screenshot.data() + static_cast<std::size_t>(y) * row,
                                    static_cast<const unsigned char*>(mapped.pData) + static_cast<std::size_t>(y) * mapped.RowPitch,
                                    row);
                    }
                    display->last_width = s_width;
                    display->last_height = s_height;
                    g_device_context->Unmap(staging, 0);
                    if (!display->screenshot_path.empty())
                    {
                        distimgui_save_bmp_rgba(display->screenshot_path.c_str(), display->last_screenshot.data(), s_width, s_height);
                    }
                }
                staging->Release();
            }
            back_buffer->Release();
        }
        display->screenshot_requested = false;
        display->screenshot_path.clear();
    }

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

extern "C" int distimgui_display_screenshot(distimgui_display* display, const char* path)
{
    if (display == nullptr || !display->open)
    {
        return 1;
    }
    display->screenshot_requested = true;
    display->screenshot_path = path != nullptr ? path : "";
    return 0;
}

extern "C" int distimgui_display_screenshot_rgba(const distimgui_display* display, unsigned char* rgba, int capacity, int* width, int* height)
{
    if (display == nullptr || display->last_screenshot.empty())
    {
        if (width != nullptr)
        {
            *width = 0;
        }
        if (height != nullptr)
        {
            *height = 0;
        }
        return 1;
    }
    if (width != nullptr)
    {
        *width = display->last_width;
    }
    if (height != nullptr)
    {
        *height = display->last_height;
    }
    const int required = static_cast<int>(display->last_screenshot.size());
    if (rgba == nullptr || capacity <= 0)
    {
        return 0;
    }
    if (capacity < required)
    {
        return 2;
    }
    std::memcpy(rgba, display->last_screenshot.data(), display->last_screenshot.size());
    return 0;
}

extern "C" int distimgui_display_set_fullscreen(distimgui_display* display, int fullscreen)
{
    if (display == nullptr || !display->open)
    {
        return 1;
    }
    return distimgui_platform_set_fullscreen(fullscreen != 0);
}

extern "C" int distimgui_display_is_fullscreen(const distimgui_display* display)
{
    if (display == nullptr || !display->open)
    {
        return 0;
    }
    return distimgui_platform_is_fullscreen();
}
