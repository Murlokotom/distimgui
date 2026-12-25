// An isolated display plugin (ADR 0018, stage D): GLFW window + OpenGL 3.2 core context + GLFW
// input + the GL3 renderer, all inside one library with no Dear ImGui header and no host import.
// The renderer is the isolated GL3 renderer plugin compiled into this library; it is reached
// through its own public export, exactly as an external loader would reach it.

#include "host/distimgui_display_plugin.h"
#include "host/distimgui_renderer_plugin.h"
#include "sdk/distimgui_sdk.hpp"

#include <GLFW/glfw3.h>
#include <cstring>
#include <string>

extern "C" const distimgui_renderer_plugin* distimgui_renderer_export_v1(void);

namespace
{
struct State
{
    const distimgui_host_services* host;
    GLFWwindow* window;
    const distimgui_renderer_plugin* renderer;
    void* renderer_state;
};

State* g_state = nullptr;

const char* KeyName(int key, char* buffer, size_t size)
{
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
    {
        buffer[0] = static_cast<char>('A' + (key - GLFW_KEY_A));
        buffer[1] = '\0';
        return buffer;
    }
    if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
    {
        buffer[0] = static_cast<char>('0' + (key - GLFW_KEY_0));
        buffer[1] = '\0';
        return buffer;
    }
    switch (key)
    {
        case GLFW_KEY_TAB:
            return "Tab";
        case GLFW_KEY_LEFT:
            return "LeftArrow";
        case GLFW_KEY_RIGHT:
            return "RightArrow";
        case GLFW_KEY_UP:
            return "UpArrow";
        case GLFW_KEY_DOWN:
            return "DownArrow";
        case GLFW_KEY_PAGE_UP:
            return "PageUp";
        case GLFW_KEY_PAGE_DOWN:
            return "PageDown";
        case GLFW_KEY_HOME:
            return "Home";
        case GLFW_KEY_END:
            return "End";
        case GLFW_KEY_INSERT:
            return "Insert";
        case GLFW_KEY_DELETE:
            return "Delete";
        case GLFW_KEY_BACKSPACE:
            return "Backspace";
        case GLFW_KEY_SPACE:
            return "Space";
        case GLFW_KEY_ENTER:
            return "Enter";
        case GLFW_KEY_ESCAPE:
            return "Escape";
        case GLFW_KEY_LEFT_CONTROL:
            return "LeftCtrl";
        case GLFW_KEY_LEFT_SHIFT:
            return "LeftShift";
        case GLFW_KEY_LEFT_ALT:
            return "LeftAlt";
        case GLFW_KEY_RIGHT_CONTROL:
            return "RightCtrl";
        case GLFW_KEY_RIGHT_SHIFT:
            return "RightShift";
        case GLFW_KEY_RIGHT_ALT:
            return "RightAlt";
        case GLFW_KEY_MINUS:
            return "Minus";
        case GLFW_KEY_COMMA:
            return "Comma";
        case GLFW_KEY_PERIOD:
            return "Period";
        case GLFW_KEY_SLASH:
            return "Slash";
        default:
            break;
    }
    if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F12)
    {
        if (key < GLFW_KEY_F10)
        {
            buffer[0] = 'F';
            buffer[1] = static_cast<char>('1' + (key - GLFW_KEY_F1));
            buffer[2] = '\0';
        }
        else
        {
            buffer[0] = 'F';
            buffer[1] = '1';
            buffer[2] = static_cast<char>('0' + (key - GLFW_KEY_F10));
            buffer[3] = '\0';
        }
        return buffer;
    }
    (void)size;
    return nullptr;
}

void OnKey(GLFWwindow* /*window*/, int key, int /*scancode*/, int action, int /*mods*/)
{
    if (g_state == nullptr || (action != GLFW_PRESS && action != GLFW_RELEASE))
    {
        return;
    }
    char buffer[8] = {0};
    const char* name = KeyName(key, buffer, sizeof(buffer));
    if (name == nullptr)
    {
        return;
    }
    const int32_t mapped = g_state->host->key_from_name(g_state->host->user, name);
    if (mapped != 0)
    {
        g_state->host->io_add_key(g_state->host->user, mapped, action == GLFW_PRESS ? 1 : 0);
    }
}

void OnChar(GLFWwindow* /*window*/, unsigned int codepoint)
{
    if (g_state == nullptr)
    {
        return;
    }
    char utf8[8] = {0};
    int length = 0;
    if (codepoint < 0x80)
    {
        utf8[0] = static_cast<char>(codepoint);
        length = 1;
    }
    else if (codepoint < 0x800)
    {
        utf8[0] = static_cast<char>(0xC0 | (codepoint >> 6));
        utf8[1] = static_cast<char>(0x80 | (codepoint & 0x3F));
        length = 2;
    }
    else if (codepoint < 0x10000)
    {
        utf8[0] = static_cast<char>(0xE0 | (codepoint >> 12));
        utf8[1] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
        utf8[2] = static_cast<char>(0x80 | (codepoint & 0x3F));
        length = 3;
    }
    else
    {
        utf8[0] = static_cast<char>(0xF0 | (codepoint >> 18));
        utf8[1] = static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F));
        utf8[2] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
        utf8[3] = static_cast<char>(0x80 | (codepoint & 0x3F));
        length = 4;
    }
    g_state->host->io_add_input_chars(g_state->host->user, utf8, static_cast<uint32_t>(length));
}

void OnScroll(GLFWwindow* /*window*/, double x, double y)
{
    if (g_state != nullptr)
    {
        g_state->host->io_add_mouse_wheel(g_state->host->user, static_cast<float>(x), static_cast<float>(y));
    }
}

int32_t DisplayInit(const distimgui_host_services* host, const distimgui_display_plugin_desc* desc, void** out_state, const char** out_reason)
{
    if (host == nullptr || out_state == nullptr || host->version < 2u)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host services version 2 (input group) are required";
        }
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }
    *out_state = nullptr;
    if (glfwInit() == GLFW_FALSE)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "glfwInit failed";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    const int width = desc != nullptr && desc->width > 0 ? desc->width : 1280;
    const int height = desc != nullptr && desc->height > 0 ? desc->height : 720;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, desc != nullptr && desc->visible == 0 ? GLFW_FALSE : GLFW_TRUE);
    const char* title = desc != nullptr && desc->title != nullptr ? desc->title : "distimgui display";
    GLFWwindow* window = glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (window == nullptr)
    {
        glfwTerminate();
        if (out_reason != nullptr)
        {
            *out_reason = "cannot create the GLFW window (OpenGL 3.2 core is required)";
        }
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }
    glfwMakeContextCurrent(window);

    State* state = new State();
    state->host = host;
    state->window = window;
    state->renderer = distimgui_renderer_export_v1();
    state->renderer_state = nullptr;
    if (state->renderer == nullptr || state->renderer->init(host, nullptr, &state->renderer_state, out_reason) != DISTIMGUI_PLUGIN_OK)
    {
        glfwDestroyWindow(window);
        glfwTerminate();
        delete state;
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }
    g_state = state;
    glfwSetKeyCallback(window, &OnKey);
    glfwSetCharCallback(window, &OnChar);
    glfwSetScrollCallback(window, &OnScroll);
    int window_width = 0;
    int window_height = 0;
    int fb_width = 0;
    int fb_height = 0;
    glfwGetWindowSize(window, &window_width, &window_height);
    glfwGetFramebufferSize(window, &fb_width, &fb_height);
    if (host->version >= 3u && window_width > 0 && window_height > 0)
    {
        host->io_set_display_size(host->user, static_cast<float>(window_width), static_cast<float>(window_height));
        host->io_set_framebuffer_scale(host->user,
                                       static_cast<float>(fb_width) / static_cast<float>(window_width),
                                       static_cast<float>(fb_height) / static_cast<float>(window_height));
    }
    else
    {
        host->io_set_display_size(host->user, static_cast<float>(fb_width), static_cast<float>(fb_height));
    }
    *out_state = state;
    return DISTIMGUI_PLUGIN_OK;
}

void DisplayShutdown(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    if (state == nullptr)
    {
        return;
    }
    g_state = nullptr;
    if (state->renderer != nullptr && state->renderer_state != nullptr)
    {
        state->renderer->shutdown(state->renderer_state);
    }
    if (state->window != nullptr)
    {
        glfwDestroyWindow(state->window);
    }
    glfwTerminate();
    delete state;
}

int32_t DisplayBeginFrame(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    if (state == nullptr)
    {
        return 1;
    }
    glfwPollEvents();
    if (glfwWindowShouldClose(state->window) != 0)
    {
        return 1;
    }
    glfwMakeContextCurrent(state->window);

    int window_width = 0;
    int window_height = 0;
    int fb_width = 0;
    int fb_height = 0;
    glfwGetWindowSize(state->window, &window_width, &window_height);
    glfwGetFramebufferSize(state->window, &fb_width, &fb_height);
    if (state->host->version >= 3u && window_width > 0 && window_height > 0 && fb_width > 0 && fb_height > 0)
    {
        state->host->io_set_display_size(state->host->user, static_cast<float>(window_width), static_cast<float>(window_height));
        state->host->io_set_framebuffer_scale(state->host->user,
                                              static_cast<float>(fb_width) / static_cast<float>(window_width),
                                              static_cast<float>(fb_height) / static_cast<float>(window_height));
    }
    else if (fb_width > 0 && fb_height > 0)
    {
        // Services version 2 has no framebuffer scale: display size is the framebuffer size.
        state->host->io_set_display_size(state->host->user, static_cast<float>(fb_width), static_cast<float>(fb_height));
    }
    double cursor_x = 0.0;
    double cursor_y = 0.0;
    glfwGetCursorPos(state->window, &cursor_x, &cursor_y);
    state->host->io_add_mouse_pos(state->host->user, static_cast<float>(cursor_x), static_cast<float>(cursor_y));
    for (int button = 0; button < 3; button++)
    {
        const int down = glfwGetMouseButton(state->window, button) == GLFW_PRESS ? 1 : 0;
        state->host->io_add_mouse_button(state->host->user, button, down);
    }
    return 0;
}

void DisplayPresent(void* state_ptr, const distimgui_draw_data* draw_data)
{
    State* state = static_cast<State*>(state_ptr);
    if (state == nullptr || state->renderer == nullptr || state->renderer_state == nullptr)
    {
        return;
    }
    state->renderer->render_draw_data(state->renderer_state, draw_data);
    state->host->textures_processed(state->host->user);
    glfwSwapBuffers(state->window);
}

void DisplaySize(void* state_ptr, int32_t* width, int32_t* height)
{
    State* state = static_cast<State*>(state_ptr);
    int fb_width = 0;
    int fb_height = 0;
    if (state != nullptr && state->window != nullptr)
    {
        glfwGetFramebufferSize(state->window, &fb_width, &fb_height);
    }
    if (width != nullptr)
    {
        *width = fb_width;
    }
    if (height != nullptr)
    {
        *height = fb_height;
    }
}

const char* DisplayManifest(void)
{
    static const std::string manifest = []()
    {
        distimgui::sdk::Manifest m("acme.display.glfw.gl3", "Isolated GLFW + OpenGL 3 display", "0.1.0", "isolated");
        m.services(2, 3)
            .capability("window.system", "glfw")
            .capability("renderer", "opengl3")
            .capability("input", "mouse,keyboard,text")
            .requirement("services_min", "2");
        return m.json();
    }();
    return manifest.c_str();
}

const distimgui_display_plugin kExport = {
    sizeof(distimgui_display_plugin),
    DISTIMGUI_PLUGIN_ISOLATION_C_ABI,
    2u,
    3u,
    "acme.display.glfw.gl3",
    "Isolated GLFW + OpenGL 3 display",
    "0.1.0",
#if defined(__clang__)
    "clang " __clang_version__,
#elif defined(__GNUC__)
    "gcc " __VERSION__,
#else
    "unknown",
#endif
    &DisplayInit,
    &DisplayShutdown,
    &DisplayBeginFrame,
    &DisplayPresent,
    &DisplaySize,
    &DisplayManifest,
};
}  // namespace

extern "C" DISTIMGUI_PLUGIN_API const distimgui_display_plugin* distimgui_display_export_v1(void)
{
    return &kExport;
}
