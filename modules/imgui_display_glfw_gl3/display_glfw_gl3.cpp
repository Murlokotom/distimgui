#include "imgui.h"

#include "dist/distimgui_display.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_screenshot.h"

#if defined(_WIN32)
#include <windows.h>
#endif
#include <GL/gl.h>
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
bool g_initialised = false;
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
        return 2;  // one display per process: the platform module owns a single window
    }

    const distimgui_window_desc window = {
        description != nullptr ? description->width : 1280,
        description != nullptr ? description->height : 720,
        description != nullptr ? description->title : "distributed_imgui",
        1, /* OpenGL context */
        description != nullptr ? description->visible : 1,
    };

    if (distimgui_platform_window_create(&window) != 0)
    {
        return 3;
    }

    ImGuiIO& io = ImGui::GetIO();
    if (description != nullptr && description->viewports != 0)
    {
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    }

    if (distimgui_platform_init(nullptr, 1) != 0)
    {
        distimgui_platform_window_destroy();
        return 4;
    }
    if (distimgui_renderer_init(nullptr) != 0)
    {
        distimgui_platform_shutdown();
        distimgui_platform_window_destroy();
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

    if (distimgui_platform_poll_events() != 0)
    {
        display->should_close = true;
        return 1;
    }

    distimgui_platform_make_context_current();
    distimgui_platform_new_frame();
    distimgui_renderer_new_frame();
    // ImGui_ImplGlfw_NewFrame() already sets DisplaySize (window/screen coordinates) and
    // DisplayFramebufferScale (framebuffer / window). Do not overwrite DisplaySize with the
    // framebuffer size here: on HiDPI displays that makes rendering coordinates larger than the
    // mouse input coordinates and clicks land to the right of the cursor.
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
    distimgui_platform_get_framebuffer_size(&width, &height);
    if (width > 0 && height > 0)
    {
        // The application cannot clear the framebuffer (it has no GL), so the display does it.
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
        distimgui_platform_swap_buffers();
    }

    if (display->viewports)
    {
        distimgui_platform_update_windows();
    }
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
    distimgui_platform_get_framebuffer_size(width, height);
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
        distimgui_platform_window_destroy();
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
