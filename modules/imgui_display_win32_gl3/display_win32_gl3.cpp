// Display module: Win32 window + WGL OpenGL 3.2 core context + Win32 platform backend +
// OpenGL 3 renderer. The application sees only dist/distimgui_display.h (ADR 0010).

#include "imgui.h"

#include "backends/imgui_impl_win32.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_screenshot.h"

#include <windows.h>

#include <GL/gl.h>
#include <cstring>
#include <string>
#include <vector>

#ifndef WGL_CONTEXT_MAJOR_VERSION_ARB
#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001
#endif
#ifndef WGL_DRAW_TO_WINDOW_ARB
#define WGL_DRAW_TO_WINDOW_ARB 0x2001
#define WGL_SUPPORT_OPENGL_ARB 0x2010
#define WGL_DOUBLE_BUFFER_ARB 0x2011
#define WGL_PIXEL_TYPE_ARB 0x2013
#define WGL_TYPE_RGBA_ARB 0x202B
#define WGL_COLOR_BITS_ARB 0x2014
#define WGL_DEPTH_BITS_ARB 0x2022
#define WGL_STENCIL_BITS_ARB 0x2023
#endif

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
typedef HGLRC(WINAPI* PFNWGLCreateContextAttribsARBProc)(HDC, HGLRC, const int*);
typedef BOOL(WINAPI* PFNWGLSwapIntervalEXTProc)(int);

HWND g_hwnd = nullptr;
HDC g_dc = nullptr;
HGLRC g_glrc = nullptr;
bool g_initialised = false;
bool g_destroying_window = false;
PFNWGLSwapIntervalEXTProc g_swap_interval = nullptr;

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

bool CreateWindowAndContext(const distimgui_display_desc* description)
{
    ImGui_ImplWin32_EnableDpiAwareness();

    WNDCLASSEXW window_class = {};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_CLASSDC;
    window_class.lpfnWndProc = WndProc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.lpszClassName = L"distimgui_display_win32_gl3";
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

    g_dc = GetDC(g_hwnd);
    if (g_dc == nullptr)
    {
        return false;
    }

    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;
    const int format = ChoosePixelFormat(g_dc, &pfd);
    if (format == 0 || SetPixelFormat(g_dc, format, &pfd) == 0)
    {
        return false;
    }

    // Create a temporary legacy context so wglGetProcAddress can resolve the WGL extension entry
    // points, then request a 3.2 core context for the OpenGL 3 renderer.
    HGLRC temporary = wglCreateContext(g_dc);
    if (temporary == nullptr || wglMakeCurrent(g_dc, temporary) == 0)
    {
        return false;
    }

    PROC raw_create_context_attribs = wglGetProcAddress("wglCreateContextAttribsARB");
    PROC raw_swap_interval = wglGetProcAddress("wglSwapIntervalEXT");
    PFNWGLCreateContextAttribsARBProc create_context_attribs = nullptr;
    g_swap_interval = nullptr;
    static_assert(sizeof(create_context_attribs) == sizeof(raw_create_context_attribs), "WGL function pointer size mismatch");
    static_assert(sizeof(g_swap_interval) == sizeof(raw_swap_interval), "WGL function pointer size mismatch");
    std::memcpy(&create_context_attribs, &raw_create_context_attribs, sizeof(create_context_attribs));
    std::memcpy(&g_swap_interval, &raw_swap_interval, sizeof(g_swap_interval));

    HGLRC context = nullptr;
    if (create_context_attribs != nullptr)
    {
        const int attribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB,
            3,
            WGL_CONTEXT_MINOR_VERSION_ARB,
            2,
            WGL_CONTEXT_PROFILE_MASK_ARB,
            WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0,
        };
        context = create_context_attribs(g_dc, nullptr, attribs);
    }
    if (context != nullptr)
    {
        wglMakeCurrent(g_dc, context);
        wglDeleteContext(temporary);
        g_glrc = context;
    }
    else
    {
        g_glrc = temporary;
    }
    if (g_swap_interval != nullptr)
    {
        g_swap_interval(1);
    }
    return true;
}

void DestroyWindowAndContext()
{
    if (g_glrc != nullptr)
    {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(g_glrc);
        g_glrc = nullptr;
    }
    if (g_dc != nullptr && g_hwnd != nullptr)
    {
        ReleaseDC(g_hwnd, g_dc);
        g_dc = nullptr;
    }
    if (g_hwnd != nullptr)
    {
        g_destroying_window = true;
        DestroyWindow(g_hwnd);
        g_destroying_window = false;
        g_hwnd = nullptr;
    }
    UnregisterClassW(L"distimgui_display_win32_gl3", GetModuleHandleW(nullptr));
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
    if (!CreateWindowAndContext(description))
    {
        DestroyWindowAndContext();
        return 3;
    }
    if (description == nullptr || description->visible != 0)
    {
        ShowWindow(g_hwnd, SW_SHOWDEFAULT);
        UpdateWindow(g_hwnd);
    }

    ImGuiIO& io = ImGui::GetIO();
    if (description != nullptr && description->viewports != 0)
    {
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    }

    if (distimgui_platform_init(g_hwnd, 1) != 0)
    {
        DestroyWindowAndContext();
        return 4;
    }
    if (distimgui_renderer_init(nullptr) != 0)
    {
        distimgui_platform_shutdown();
        DestroyWindowAndContext();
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

    wglMakeCurrent(g_dc, g_glrc);
    distimgui_platform_new_frame();
    distimgui_renderer_new_frame();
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

    wglMakeCurrent(g_dc, g_glrc);
    glViewport(0, 0, width, height);
    glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    distimgui_renderer_render_draw_data(ImGui::GetDrawData());
    if (display->screenshot_requested)
    {
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadBuffer(GL_BACK);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        display->last_screenshot.resize(pixels.size());
        const std::size_t row = static_cast<std::size_t>(width) * 4u;
        for (int y = 0; y < height; y++)
        {
            std::memcpy(display->last_screenshot.data() + static_cast<std::size_t>(y) * row,
                        pixels.data() + static_cast<std::size_t>(height - 1 - y) * row,
                        row);
        }
        display->last_width = width;
        display->last_height = height;
        if (!display->screenshot_path.empty())
        {
            distimgui_save_bmp_rgba(display->screenshot_path.c_str(), display->last_screenshot.data(), width, height);
        }
        display->screenshot_requested = false;
        display->screenshot_path.clear();
    }
    if (display->viewports)
    {
        distimgui_platform_update_windows();
    }
    SwapBuffers(g_dc);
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
        DestroyWindowAndContext();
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
