// V6 smoke test: the runtime and every non-renderer module are linked statically; the renderer is
// a plugin loaded at run time. Proves the hybrid composition end to end: window, GL context,
// plugin resolution, one rendered frame, clean shutdown.

#include "imgui.h"

#include "dist/distimgui_demo.h"
#include "dist/distimgui_fonts.h"
#include "dist/distimgui_module.h"
#include "dist/distimgui_platform.h"

#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#ifndef DISTIMGUI_RENDERER_PLUGIN
#define DISTIMGUI_RENDERER_PLUGIN "libimgui_renderer_gl3.dll"
#endif

namespace
{
void* OpenLibrary(const char* path)
{
#if defined(_WIN32)
    return reinterpret_cast<void*>(LoadLibraryA(path));
#else
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
}

void* ResolveSymbol(void* library, const char* name)
{
#if defined(_WIN32)
    return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(library), name));
#else
    return dlsym(library, name);
#endif
}

typedef int (*RendererInit)(void*);
typedef void (*RendererNewFrame)();
typedef void (*RendererRender)(ImDrawData*);
typedef void (*RendererShutdown)();
}  // namespace

int main()
{
    std::printf("variant: v6-hybrid (static runtime, renderer plugin)\n");

    void* renderer_library = OpenLibrary(DISTIMGUI_RENDERER_PLUGIN);
    if (renderer_library == nullptr)
    {
        std::fprintf(stderr, "cannot load renderer plugin '%s'\n", DISTIMGUI_RENDERER_PLUGIN);
        return 1;
    }

    RendererInit renderer_init = reinterpret_cast<RendererInit>(ResolveSymbol(renderer_library, "distimgui_renderer_init"));
    RendererNewFrame renderer_new_frame = reinterpret_cast<RendererNewFrame>(ResolveSymbol(renderer_library, "distimgui_renderer_new_frame"));
    RendererRender renderer_render = reinterpret_cast<RendererRender>(ResolveSymbol(renderer_library, "distimgui_renderer_render_draw_data"));
    RendererShutdown renderer_shutdown = reinterpret_cast<RendererShutdown>(ResolveSymbol(renderer_library, "distimgui_renderer_shutdown"));
    if (!renderer_init || !renderer_new_frame || !renderer_render || !renderer_shutdown)
    {
        std::fprintf(stderr, "renderer plugin is missing entry points\n");
        return 2;
    }

    // ABI check against the plugin's own report.
    const char* (*hash_getter)() = reinterpret_cast<const char* (*)()>(ResolveSymbol(renderer_library, "distimgui_plugin_abi"));
    if (hash_getter == nullptr || std::strcmp(hash_getter(), distimgui_abi_hash()) != 0)
    {
        std::fprintf(stderr, "renderer plugin ABI mismatch\n");
        return 3;
    }

    if (glfwInit() == GLFW_FALSE)
    {
        std::fprintf(stderr, "glfwInit failed\n");
        return 4;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(640, 480, "v6 smoke", nullptr, nullptr);
    if (window == nullptr)
    {
        std::fprintf(stderr, "glfwCreateWindow failed\n");
        glfwTerminate();
        return 5;
    }
    glfwMakeContextCurrent(window);

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "font module failed\n");
        return 6;
    }
    io.Fonts->AddFontDefault();

    if (distimgui_platform_init(window, 1) != 0)
    {
        std::fprintf(stderr, "platform module failed\n");
        return 7;
    }
    if (renderer_init(nullptr) != 0)
    {
        std::fprintf(stderr, "renderer plugin init failed\n");
        return 8;
    }

    bool ok = true;
    for (int frame = 0; frame < 8 && ok; frame++)
    {
        glfwPollEvents();
        distimgui_platform_new_frame();
        renderer_new_frame();
        ImGui::NewFrame();
        distimgui_demo_show_window();
        ImGui::Render();

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width > 0 && height > 0)
        {
            glViewport(0, 0, width, height);
            glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            renderer_render(ImGui::GetDrawData());
        }
        glfwSwapBuffers(window);
    }

    renderer_shutdown();
    distimgui_platform_shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();

    std::printf("v6 smoke: %s\n", ok ? "ok" : "failed");
    return ok ? 0 : 9;
}
