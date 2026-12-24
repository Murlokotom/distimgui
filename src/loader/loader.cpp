// Implementation of the module loader helpers (ADR 0009).
//
// One place that knows how to open a library, verify the ABI hash and resolve entry points, so that
// applications never write LoadLibrary/GetProcAddress by hand.

#include "loader/distimgui_loader.h"

#include "dist/distimgui_module.h"

#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

struct distimgui_module
{
    void* library;
};

struct distimgui_fonts
{
    distimgui_module base;
    int (*apply)();
    const char* (*module_name)();
    const char* (*rasterizer)();
};

struct distimgui_plot
{
    distimgui_module base;
    const char* kind;
    int (*init)();
    void (*shutdown)();
    void (*demo)(int);
    const char* (*version)();
};

struct distimgui_renderer_handle
{
    distimgui_module base;
    int (*init)(void*);
    void (*new_frame)();
    void (*render_draw_data)(void*);
    void (*shutdown)();
};

struct distimgui_platform_handle
{
    distimgui_module base;
    int (*init)(void*, int);
    int (*enable_viewports)(int);
    void (*new_frame)();
    void (*update_windows)();
    int (*handle_message)(void*, unsigned int, uintptr_t, intptr_t);
    int (*window_create)(const void*);
    void* (*native_handle)();
    int (*poll_events)();
    void (*make_context_current)();
    void (*get_framebuffer_size)(int*, int*);
    void (*swap_buffers)();
    void (*window_destroy)();
    void (*shutdown)();
};

namespace
{
thread_local char g_error[512] = {0};

void SetError(const char* message)
{
    std::snprintf(g_error, sizeof(g_error), "%s", message != nullptr ? message : "");
}

void SetErrorF(const char* format, const char* detail)
{
    std::snprintf(g_error, sizeof(g_error), format, detail != nullptr ? detail : "");
}

void* OpenNative(const char* path)
{
#if defined(_WIN32)
    return reinterpret_cast<void*>(LoadLibraryA(path));
#else
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
}

void CloseNative(void* library)
{
    if (library == nullptr)
    {
        return;
    }
#if defined(_WIN32)
    FreeLibrary(reinterpret_cast<HMODULE>(library));
#else
    dlclose(library);
#endif
}

void* SymbolNative(void* library, const char* name)
{
#if defined(_WIN32)
    return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(library), name));
#else
    return dlsym(library, name);
#endif
}

// Every module reports the ABI hash it was built for. Plugins that import the runtime report it
// through distimgui_plugin_abi() instead, because an import cannot be re-exported.
const char* ModuleAbiHash(void* library)
{
    const char* (*getter)() =
        reinterpret_cast<const char* (*)()>(SymbolNative(library, "distimgui_abi_hash"));
    if (getter == nullptr)
    {
        getter = reinterpret_cast<const char* (*)()>(SymbolNative(library, "distimgui_plugin_abi"));
    }
    return getter != nullptr ? getter() : nullptr;
}

bool VerifyAbi(void* library, const char* path)
{
    const char* actual = ModuleAbiHash(library);
    if (actual == nullptr)
    {
        SetErrorF("module exports no ABI hash: %s", path);
        return false;
    }
    const char* expected = distimgui_abi_hash();
    if (std::strcmp(actual, expected) != 0)
    {
        std::snprintf(g_error, sizeof(g_error), "ABI mismatch in '%s' (expected %.8s..., got %.8s...)", path, expected,
                      actual);
        return false;
    }
    return true;
}

template <typename T>
bool ResolveInto(void* library, const char* name, T& target, const char* path)
{
    target = reinterpret_cast<T>(SymbolNative(library, name));
    if (target == nullptr)
    {
        std::snprintf(g_error, sizeof(g_error), "module has no '%s': %s", name, path);
        return false;
    }
    return true;
}
} // namespace

extern "C" const char* distimgui_loader_error(void)
{
    return g_error;
}

// ---------------------------------------------------------------------------------------------
// generic

extern "C" distimgui_module* distimgui_loader_open(const char* path)
{
    if (path == nullptr)
    {
        SetError("module path is null");
        return nullptr;
    }
    void* library = OpenNative(path);
    if (library == nullptr)
    {
        SetErrorF("cannot open module: %s", path);
        return nullptr;
    }
    if (!VerifyAbi(library, path))
    {
        CloseNative(library);
        return nullptr;
    }

    distimgui_module* module = new distimgui_module();
    module->library = library;
    return module;
}

extern "C" void distimgui_loader_close(distimgui_module* module)
{
    if (module == nullptr)
    {
        return;
    }
    CloseNative(module->library);
    delete module;
}

extern "C" void* distimgui_loader_symbol(const distimgui_module* module, const char* name)
{
    if (module == nullptr || name == nullptr)
    {
        SetError("module or symbol name is null");
        return nullptr;
    }
    return SymbolNative(module->library, name);
}

// ---------------------------------------------------------------------------------------------
// fonts

extern "C" distimgui_fonts* distimgui_loader_fonts_open(const char* path)
{
    distimgui_module* base = distimgui_loader_open(path);
    if (base == nullptr)
    {
        return nullptr;
    }

    distimgui_fonts* fonts = new distimgui_fonts();
    fonts->base = *base;
    delete base;

    if (!ResolveInto(fonts->base.library, "distimgui_fonts_apply", fonts->apply, path) ||
        !ResolveInto(fonts->base.library, "distimgui_fonts_module", fonts->module_name, path) ||
        !ResolveInto(fonts->base.library, "distimgui_fonts_rasterizer", fonts->rasterizer, path))
    {
        distimgui_loader_fonts_close(fonts);
        return nullptr;
    }
    return fonts;
}

extern "C" int distimgui_loader_fonts_apply(distimgui_fonts* fonts)
{
    return fonts != nullptr ? fonts->apply() : 1;
}

extern "C" const char* distimgui_loader_fonts_name(const distimgui_fonts* fonts)
{
    return fonts != nullptr ? fonts->module_name() : "";
}

extern "C" const char* distimgui_loader_fonts_rasterizer(const distimgui_fonts* fonts)
{
    return fonts != nullptr ? fonts->rasterizer() : "";
}

extern "C" void distimgui_loader_fonts_close(distimgui_fonts* fonts)
{
    if (fonts == nullptr)
    {
        return;
    }
    CloseNative(fonts->base.library);
    delete fonts;
}

// ---------------------------------------------------------------------------------------------
// plot (ImPlot / ImPlot3D)

extern "C" distimgui_plot* distimgui_loader_plot_open(const char* path)
{
    distimgui_module* base = distimgui_loader_open(path);
    if (base == nullptr)
    {
        return nullptr;
    }

    distimgui_plot* plot = new distimgui_plot();
    plot->base = *base;
    delete base;

    // ImPlot and ImPlot3D expose the same shape under different prefixes.
    if (ResolveInto(plot->base.library, "distimgui_implot_init", plot->init, path))
    {
        plot->kind = "implot";
        if (!ResolveInto(plot->base.library, "distimgui_implot_shutdown", plot->shutdown, path) ||
            !ResolveInto(plot->base.library, "distimgui_implot_demo", plot->demo, path) ||
            !ResolveInto(plot->base.library, "distimgui_implot_version", plot->version, path))
        {
            distimgui_loader_plot_close(plot);
            return nullptr;
        }
        return plot;
    }

    if (ResolveInto(plot->base.library, "distimgui_implot3d_init", plot->init, path))
    {
        plot->kind = "implot3d";
        if (!ResolveInto(plot->base.library, "distimgui_implot3d_shutdown", plot->shutdown, path) ||
            !ResolveInto(plot->base.library, "distimgui_implot3d_demo", plot->demo, path) ||
            !ResolveInto(plot->base.library, "distimgui_implot3d_version", plot->version, path))
        {
            distimgui_loader_plot_close(plot);
            return nullptr;
        }
        return plot;
    }

    SetErrorF("module is neither ImPlot nor ImPlot3D: %s", path);
    distimgui_loader_plot_close(plot);
    return nullptr;
}

extern "C" const char* distimgui_loader_plot_kind(const distimgui_plot* plot)
{
    return plot != nullptr ? plot->kind : "";
}

extern "C" const char* distimgui_loader_plot_version(const distimgui_plot* plot)
{
    return plot != nullptr ? plot->version() : "";
}

extern "C" int distimgui_loader_plot_init(distimgui_plot* plot)
{
    return plot != nullptr ? plot->init() : 1;
}

extern "C" void distimgui_loader_plot_shutdown(distimgui_plot* plot)
{
    if (plot != nullptr)
    {
        plot->shutdown();
    }
}

extern "C" void distimgui_loader_plot_demo(distimgui_plot* plot, int show)
{
    if (plot != nullptr)
    {
        plot->demo(show);
    }
}

extern "C" void distimgui_loader_plot_close(distimgui_plot* plot)
{
    if (plot == nullptr)
    {
        return;
    }
    CloseNative(plot->base.library);
    delete plot;
}

// ---------------------------------------------------------------------------------------------
// renderer

extern "C" distimgui_renderer_handle* distimgui_loader_renderer_open(const char* path)
{
    distimgui_module* base = distimgui_loader_open(path);
    if (base == nullptr)
    {
        return nullptr;
    }

    distimgui_renderer_handle* renderer = new distimgui_renderer_handle();
    renderer->base = *base;
    delete base;

    if (!ResolveInto(renderer->base.library, "distimgui_renderer_init", renderer->init, path) ||
        !ResolveInto(renderer->base.library, "distimgui_renderer_new_frame", renderer->new_frame, path) ||
        !ResolveInto(renderer->base.library, "distimgui_renderer_render_draw_data", renderer->render_draw_data, path) ||
        !ResolveInto(renderer->base.library, "distimgui_renderer_shutdown", renderer->shutdown, path))
    {
        distimgui_loader_renderer_close(renderer);
        return nullptr;
    }
    return renderer;
}

extern "C" int distimgui_loader_renderer_init(distimgui_renderer_handle* renderer, void* native_params)
{
    return renderer != nullptr ? renderer->init(native_params) : 1;
}

extern "C" void distimgui_loader_renderer_new_frame(distimgui_renderer_handle* renderer)
{
    if (renderer != nullptr)
    {
        renderer->new_frame();
    }
}

extern "C" void distimgui_loader_renderer_render_draw_data(distimgui_renderer_handle* renderer, void* draw_data)
{
    if (renderer != nullptr)
    {
        renderer->render_draw_data(draw_data);
    }
}

extern "C" void distimgui_loader_renderer_shutdown(distimgui_renderer_handle* renderer)
{
    if (renderer != nullptr)
    {
        renderer->shutdown();
    }
}

extern "C" void distimgui_loader_renderer_close(distimgui_renderer_handle* renderer)
{
    if (renderer == nullptr)
    {
        return;
    }
    CloseNative(renderer->base.library);
    delete renderer;
}

// ---------------------------------------------------------------------------------------------
// platform

extern "C" distimgui_platform_handle* distimgui_loader_platform_open(const char* path)
{
    distimgui_module* base = distimgui_loader_open(path);
    if (base == nullptr)
    {
        return nullptr;
    }

    distimgui_platform_handle* platform = new distimgui_platform_handle();
    platform->base = *base;
    delete base;

    if (!ResolveInto(platform->base.library, "distimgui_platform_init", platform->init, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_enable_viewports", platform->enable_viewports, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_new_frame", platform->new_frame, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_update_windows", platform->update_windows, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_handle_message", platform->handle_message, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_window_create", platform->window_create, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_native_handle", platform->native_handle, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_poll_events", platform->poll_events, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_make_context_current", platform->make_context_current,
                     path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_get_framebuffer_size", platform->get_framebuffer_size,
                     path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_swap_buffers", platform->swap_buffers, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_window_destroy", platform->window_destroy, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_shutdown", platform->shutdown, path))
    {
        distimgui_loader_platform_close(platform);
        return nullptr;
    }
    return platform;
}

extern "C" int distimgui_loader_platform_init(distimgui_platform_handle* platform, void* native_display,
                                              int install_callbacks)
{
    return platform != nullptr ? platform->init(native_display, install_callbacks) : 1;
}

extern "C" int distimgui_loader_platform_enable_viewports(distimgui_platform_handle* platform, int enable)
{
    return platform != nullptr ? platform->enable_viewports(enable) : 1;
}

extern "C" void distimgui_loader_platform_new_frame(distimgui_platform_handle* platform)
{
    if (platform != nullptr)
    {
        platform->new_frame();
    }
}

extern "C" void distimgui_loader_platform_update_windows(distimgui_platform_handle* platform)
{
    if (platform != nullptr)
    {
        platform->update_windows();
    }
}

extern "C" int distimgui_loader_platform_handle_message(distimgui_platform_handle* platform, void* native_window,
                                                        unsigned int message, uintptr_t wparam, intptr_t lparam)
{
    return platform != nullptr ? platform->handle_message(native_window, message, wparam, lparam) : 0;
}

extern "C" int distimgui_loader_platform_window_create(distimgui_platform_handle* platform, void* description)
{
    return platform != nullptr ? platform->window_create(description) : 1;
}

extern "C" void* distimgui_loader_platform_native_handle(distimgui_platform_handle* platform)
{
    return platform != nullptr ? platform->native_handle() : nullptr;
}

extern "C" int distimgui_loader_platform_poll_events(distimgui_platform_handle* platform)
{
    return platform != nullptr ? platform->poll_events() : 1;
}

extern "C" void distimgui_loader_platform_make_context_current(distimgui_platform_handle* platform)
{
    if (platform != nullptr)
    {
        platform->make_context_current();
    }
}

extern "C" void distimgui_loader_platform_get_framebuffer_size(distimgui_platform_handle* platform, int* width,
                                                               int* height)
{
    if (platform != nullptr)
    {
        platform->get_framebuffer_size(width, height);
    }
}

extern "C" void distimgui_loader_platform_swap_buffers(distimgui_platform_handle* platform)
{
    if (platform != nullptr)
    {
        platform->swap_buffers();
    }
}

extern "C" void distimgui_loader_platform_window_destroy(distimgui_platform_handle* platform)
{
    if (platform != nullptr)
    {
        platform->window_destroy();
    }
}

extern "C" void distimgui_loader_platform_shutdown(distimgui_platform_handle* platform)
{
    if (platform != nullptr)
    {
        platform->shutdown();
    }
}

extern "C" void distimgui_loader_platform_close(distimgui_platform_handle* platform)
{
    if (platform == nullptr)
    {
        return;
    }
    CloseNative(platform->base.library);
    delete platform;
}
