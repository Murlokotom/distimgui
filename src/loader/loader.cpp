// Implementation of the module loader helpers (ADR 0009).
//
// One place that knows how to open a library, verify the ABI hash and resolve entry points, so that
// applications never write LoadLibrary/GetProcAddress by hand.

#include "dist/distimgui_module.h"
#include "host/distimgui_imgui_abi.h"
#include "loader/distimgui_loader.h"
#include "tunnel/distimgui_tunnel.h"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dirent.h>
#include <dlfcn.h>
#endif

struct distimgui_module
{
    void* library;
    const distimgui_module_info* info;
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

// Every shared module exports its identity under this well-known name (ADR 0013). Plugins have no
// identity: they are part of the host's image and report only their ABI hash.
const distimgui_module_info* ModuleIdentity(void* library)
{
    typedef const distimgui_module_info* (*identity_fn)(void);
    identity_fn getter = reinterpret_cast<identity_fn>(SymbolNative(library, "distimgui_module_identity"));
    return getter != nullptr ? getter() : nullptr;
}

distimgui_compat_policy ParsePolicy(const char* text)
{
    if (text == nullptr)
    {
        return DISTIMGUI_COMPAT_EXACT;
    }
    if (std::strcmp(text, "range") == 0)
    {
        return DISTIMGUI_COMPAT_RANGE;
    }
    if (std::strcmp(text, "any") == 0)
    {
        return DISTIMGUI_COMPAT_ANY;
    }
    return DISTIMGUI_COMPAT_EXACT;
}

distimgui_compat_policy g_policy = ParsePolicy(std::getenv("DISTIMGUI_COMPAT_POLICY"));

// Every module reports the ABI hash it was built for. Plugins that import the runtime report it
// through distimgui_plugin_abi() instead, because an import cannot be re-exported.
const char* ModuleAbiHash(void* library)
{
    const char* (*getter)() = reinterpret_cast<const char* (*)()>(SymbolNative(library, "distimgui_abi_hash"));
    if (getter == nullptr)
    {
        getter = reinterpret_cast<const char* (*)()>(SymbolNative(library, "distimgui_plugin_abi"));
    }
    return getter != nullptr ? getter() : nullptr;
}

bool VerifyExact(void* library, const char* path)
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
        std::snprintf(g_error, sizeof(g_error), "ABI mismatch in '%s' (expected %.8s..., got %.8s...)", path, expected, actual);
        return false;
    }
    return true;
}

// The range policy asks the module what it was built to support instead of comparing hashes. It is
// weaker by construction: Dear ImGui's context layout is not stable, so a module rebuilt against
// another version is accepted only because the caller asked for that trade.
bool VerifyRange(const distimgui_module_info* info, const char* path)
{
    if (info == nullptr)
    {
        SetErrorF("module declares no identity; the range policy needs one: %s", path);
        return false;
    }
    bool saw_imgui = false;
    for (uint32_t i = 0; i < info->compat_count; i++)
    {
        const distimgui_compat& compat = info->compat[i];
        if (compat.dependency == nullptr || std::strcmp(compat.dependency, "imgui") != 0)
        {
            continue;
        }
        saw_imgui = true;
        const char* reason = nullptr;
        const int code = distimgui_compat_check(&compat, distimgui_imgui_version(), distimgui_abi_version(), distimgui_host_features(), &reason);
        if (code != 0)
        {
            std::snprintf(g_error,
                          sizeof(g_error),
                          "incompatible module '%s' (%s): %s (module built for Dear ImGui %u..%u, host has %u)",
                          path,
                          info->module_id != nullptr ? info->module_id : "unknown",
                          reason != nullptr ? reason : "compatibility check failed",
                          compat.min_version,
                          compat.max_version,
                          distimgui_imgui_version());
            return false;
        }
    }
    if (!saw_imgui)
    {
        SetErrorF("module declares no Dear ImGui compatibility: %s", path);
        return false;
    }
    return true;
}

bool VerifyModule(void* library, const distimgui_module_info* info, const char* path)
{
    switch (g_policy)
    {
        case DISTIMGUI_COMPAT_RANGE:
            return VerifyRange(info, path);
        case DISTIMGUI_COMPAT_ANY:
            return true;
        case DISTIMGUI_COMPAT_EXACT:
        default:
            return VerifyExact(library, path);
    }
}

std::vector<std::string> ListSharedLibraries(const char* directory)
{
    std::vector<std::string> paths;
    std::string prefix = directory != nullptr ? directory : ".";
    if (!prefix.empty() && prefix.back() != '/' && prefix.back() != '\\')
    {
        prefix += '/';
    }
#if defined(_WIN32)
    WIN32_FIND_DATAA entry;
    HANDLE handle = FindFirstFileA((prefix + "*.dll").c_str(), &entry);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return paths;
    }
    do
    {
        paths.push_back(prefix + entry.cFileName);
    } while (FindNextFileA(handle, &entry) != 0);
    FindClose(handle);
#else
    DIR* dir = opendir(prefix.c_str());
    if (dir == nullptr)
    {
        return paths;
    }
    while (dirent* entry = readdir(dir))
    {
        const std::string name = entry->d_name;
        if (name.size() > 3 && name.compare(name.size() - 3, 3, ".so") == 0)
        {
            paths.push_back(prefix + name);
        }
    }
    closedir(dir);
#endif
    return paths;
}

template <typename T> bool ResolveInto(void* library, const char* name, T& target, const char* path)
{
    target = reinterpret_cast<T>(SymbolNative(library, name));
    if (target == nullptr)
    {
        std::snprintf(g_error, sizeof(g_error), "module has no '%s': %s", name, path);
        return false;
    }
    return true;
}
}  // namespace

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
    const distimgui_module_info* info = ModuleIdentity(library);
    if (!VerifyModule(library, info, path))
    {
        CloseNative(library);
        return nullptr;
    }

    distimgui_module* module = new distimgui_module();
    module->library = library;
    module->info = info;
    return module;
}

extern "C" distimgui_compat_policy distimgui_loader_policy(void)
{
    return g_policy;
}

extern "C" void distimgui_loader_set_policy(distimgui_compat_policy policy)
{
    if (policy == DISTIMGUI_COMPAT_EXACT || policy == DISTIMGUI_COMPAT_RANGE || policy == DISTIMGUI_COMPAT_ANY)
    {
        g_policy = policy;
    }
}

extern "C" const distimgui_module_info* distimgui_loader_module_info(const distimgui_module* module)
{
    return module != nullptr ? module->info : nullptr;
}

extern "C" distimgui_module* distimgui_loader_open_by_id(const char* directory, const char* module_id)
{
    if (module_id == nullptr)
    {
        SetError("module id is null");
        return nullptr;
    }
    const std::vector<std::string> candidates = ListSharedLibraries(directory);
    for (const std::string& path : candidates)
    {
        distimgui_module* module = distimgui_loader_open(path.c_str());
        if (module == nullptr)
        {
            // Not a compatible module; keep looking, the error names the last attempt.
            continue;
        }
        if (module->info != nullptr && module->info->module_id != nullptr && std::strcmp(module->info->module_id, module_id) == 0)
        {
            return module;
        }
        distimgui_loader_close(module);
    }
    std::snprintf(g_error, sizeof(g_error), "no module with id '%s' in '%s'", module_id, directory != nullptr ? directory : ".");
    return nullptr;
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
        !ResolveInto(platform->base.library, "distimgui_platform_make_context_current", platform->make_context_current, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_get_framebuffer_size", platform->get_framebuffer_size, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_swap_buffers", platform->swap_buffers, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_window_destroy", platform->window_destroy, path) ||
        !ResolveInto(platform->base.library, "distimgui_platform_shutdown", platform->shutdown, path))
    {
        distimgui_loader_platform_close(platform);
        return nullptr;
    }
    return platform;
}

extern "C" int distimgui_loader_platform_init(distimgui_platform_handle* platform, void* native_display, int install_callbacks)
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

extern "C" int distimgui_loader_platform_handle_message(
    distimgui_platform_handle* platform, void* native_window, unsigned int message, uintptr_t wparam, intptr_t lparam)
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

extern "C" void distimgui_loader_platform_get_framebuffer_size(distimgui_platform_handle* platform, int* width, int* height)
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

// ---------------------------------------------------------------------------------------------
// isolated plugins (ADR 0018)

struct distimgui_plugin_handle
{
    void* library;
    const distimgui_plugin_export* export_table;
    distimgui_plugin_info info;
    void* state;
    char reason[256];
    char status[384];
    bool initialised;
    bool trusted;
    bool disabled_after_error;
};

namespace
{
const std::size_t kPluginExportV1Size = offsetof(distimgui_plugin_export, manifest_json) + sizeof(void*);
const std::size_t kPluginExportFlagsSize = offsetof(distimgui_plugin_export, reserved) + sizeof(uint32_t);
const std::size_t kPluginExportImguiAbiSize = offsetof(distimgui_plugin_export, imgui_abi) + sizeof(void*);
const std::size_t kPluginExportAfterLoadSize = offsetof(distimgui_plugin_export, after_load) + sizeof(void*);
const std::size_t kPluginExportBeforeUnloadSize = offsetof(distimgui_plugin_export, before_unload) + sizeof(void*);
const std::size_t kPluginExportBeginFrameSize = offsetof(distimgui_plugin_export, begin_frame) + sizeof(void*);
const std::size_t kPluginExportEndFrameSize = offsetof(distimgui_plugin_export, end_frame) + sizeof(void*);
const std::size_t kPluginExportRecoverSize = offsetof(distimgui_plugin_export, recover) + sizeof(void*);

bool HasExport(const distimgui_plugin_export* table, std::size_t end)
{
    return table != nullptr && table->struct_size >= end;
}

const distimgui_imgui_abi_entry* FindAbiEntry(const distimgui_imgui_abi_entry* entries, uint32_t count, const char* name)
{
    for (uint32_t i = 0; i < count; i++)
    {
        if (entries[i].name != nullptr && std::strcmp(entries[i].name, name) == 0)
        {
            return &entries[i];
        }
    }
    return nullptr;
}

bool CompareAbiEntries(const char* path,
                       const char* kind,
                       const distimgui_imgui_abi_entry* host_entries,
                       uint32_t host_count,
                       const distimgui_imgui_abi_entry* plugin_entries,
                       uint32_t plugin_count)
{
    if (host_count != plugin_count)
    {
        std::snprintf(
            g_error, sizeof(g_error), "ImGui ABI mismatch in '%s': %s count differs (host %u, plugin %u)", path, kind, host_count, plugin_count);
        return false;
    }
    for (uint32_t i = 0; i < host_count; i++)
    {
        const distimgui_imgui_abi_entry& host_entry = host_entries[i];
        const distimgui_imgui_abi_entry* plugin_entry = FindAbiEntry(plugin_entries, plugin_count, host_entry.name);
        if (plugin_entry == nullptr || plugin_entry->value != host_entry.value)
        {
            std::snprintf(g_error,
                          sizeof(g_error),
                          "ImGui ABI mismatch in '%s': %s %s (host %llu, plugin %llu)",
                          path,
                          kind,
                          host_entry.name != nullptr ? host_entry.name : "?",
                          static_cast<unsigned long long>(host_entry.value),
                          static_cast<unsigned long long>(plugin_entry != nullptr ? plugin_entry->value : ~0ull));
            return false;
        }
    }
    return true;
}

bool VerifyTrustedImguiAbi(const distimgui_imgui_abi* plugin_abi, const char* path)
{
    const distimgui_imgui_abi* host_abi = distimgui_imgui_abi_descriptor();
    if (plugin_abi == nullptr)
    {
        SetErrorF("trusted plugin exports no ImGui ABI descriptor: %s", path);
        return false;
    }
    if (plugin_abi->struct_size < sizeof(distimgui_imgui_abi) || plugin_abi->abi_version != DISTIMGUI_IMGUI_ABI_VERSION)
    {
        SetErrorF("trusted plugin has an incompatible ImGui ABI descriptor version: %s", path);
        return false;
    }
    if (plugin_abi->imgui_version != host_abi->imgui_version)
    {
        std::snprintf(g_error,
                      sizeof(g_error),
                      "ImGui version mismatch in trusted plugin '%s' (host %u, plugin %u)",
                      path,
                      host_abi->imgui_version,
                      plugin_abi->imgui_version);
        return false;
    }
    if (plugin_abi->pointer_size != host_abi->pointer_size)
    {
        std::snprintf(g_error,
                      sizeof(g_error),
                      "pointer size mismatch in trusted plugin '%s' (host %u, plugin %u)",
                      path,
                      host_abi->pointer_size,
                      plugin_abi->pointer_size);
        return false;
    }
    const bool host_ok = host_abi->compiler_family == DISTIMGUI_IMGUI_COMPILER_GCC || host_abi->compiler_family == DISTIMGUI_IMGUI_COMPILER_CLANG;
    const bool plugin_ok =
        plugin_abi->compiler_family == DISTIMGUI_IMGUI_COMPILER_GCC || plugin_abi->compiler_family == DISTIMGUI_IMGUI_COMPILER_CLANG;
    if (!host_ok || !plugin_ok)
    {
        std::snprintf(g_error,
                      sizeof(g_error),
                      "unsupported compiler family in trusted plugin '%s' (host %u, plugin %u; GCC and Clang are compatible)",
                      path,
                      host_abi->compiler_family,
                      plugin_abi->compiler_family);
        return false;
    }
    if (!CompareAbiEntries(path, "size", host_abi->sizes, host_abi->size_count, plugin_abi->sizes, plugin_abi->size_count))
    {
        return false;
    }
    if (!CompareAbiEntries(path, "offset", host_abi->offsets, host_abi->offset_count, plugin_abi->offsets, plugin_abi->offset_count))
    {
        return false;
    }
    if (plugin_abi->layout_hash != host_abi->layout_hash)
    {
        SetErrorF("ImGui layout hash mismatch in trusted plugin: %s", path);
        return false;
    }
    if (plugin_abi->imconfig_hash != host_abi->imconfig_hash)
    {
        SetErrorF("ImGui imconfig mismatch in trusted plugin: %s", path);
        return false;
    }
    return true;
}

void SetPluginStatus(distimgui_plugin_handle* plugin)
{
    if (plugin->disabled_after_error)
    {
        std::snprintf(plugin->status,
                      sizeof(plugin->status),
                      "plugin disabled after error: %s: %s",
                      plugin->info.module_id != nullptr ? plugin->info.module_id : "unknown",
                      plugin->reason[0] != '\0' ? plugin->reason : "plugin boundary error");
        plugin->info.status_text = plugin->status;
    }
    else
    {
        plugin->status[0] = '\0';
        plugin->info.status_text = plugin->status;
    }
}

void MarkPluginError(distimgui_plugin_handle* plugin, const char* message)
{
    if (plugin == nullptr)
    {
        return;
    }
    plugin->disabled_after_error = true;
    plugin->info.disabled_after_error = 1;
    std::snprintf(plugin->reason, sizeof(plugin->reason), "%s", message != nullptr ? message : "plugin boundary error");
    plugin->info.last_reason = plugin->reason;
    SetPluginStatus(plugin);
}

int32_t CallExportVoid(distimgui_plugin_handle* plugin, void (*fn)(void*), const char* hook)
{
    if (plugin == nullptr || !plugin->initialised || fn == nullptr)
    {
        return 0;
    }
    try
    {
        fn(plugin->state);
        return 0;
    }
    catch (...)
    {
        char message[256];
        std::snprintf(message, sizeof(message), "exception in plugin %s hook", hook);
        MarkPluginError(plugin, message);
        return 1;
    }
}

}  // namespace

extern "C" distimgui_plugin_handle* distimgui_loader_plugin_open(const char* path)
{
    if (path == nullptr)
    {
        SetError("plugin path is null");
        return nullptr;
    }
    void* library = OpenNative(path);
    if (library == nullptr)
    {
        SetErrorF("cannot open plugin: %s", path);
        return nullptr;
    }
    typedef const distimgui_plugin_export* (*plugin_export_fn)(void);
    plugin_export_fn export_fn = reinterpret_cast<plugin_export_fn>(SymbolNative(library, DISTIMGUI_PLUGIN_EXPORT_SYMBOL));
    const distimgui_plugin_export* export_table = export_fn != nullptr ? export_fn() : nullptr;
    if (export_table == nullptr)
    {
        SetErrorF("plugin exports no distimgui_plugin_export_v1: %s", path);
        CloseNative(library);
        return nullptr;
    }
    if (export_table->struct_size < kPluginExportV1Size ||
        (export_table->isolation != DISTIMGUI_PLUGIN_ISOLATION_C_ABI && export_table->isolation != DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI) ||
        export_table->init == nullptr || export_table->shutdown == nullptr || export_table->module_id == nullptr)
    {
        SetErrorF("plugin descriptor is not an isolated plugin: %s", path);
        CloseNative(library);
        return nullptr;
    }
    const bool trusted = export_table->isolation == DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI;
    if (trusted)
    {
        if (!HasExport(export_table, kPluginExportRecoverSize) || !HasExport(export_table, kPluginExportImguiAbiSize) ||
            !HasExport(export_table, kPluginExportFlagsSize) || export_table->imgui_abi == nullptr || export_table->recover == nullptr ||
            (export_table->flags & DISTIMGUI_PLUGIN_FLAG_TRUSTED) == 0u)
        {
            SetErrorF("trusted plugin descriptor is missing the trusted flag, ImGui ABI probe or recovery hook: %s", path);
            CloseNative(library);
            return nullptr;
        }
        if (!VerifyTrustedImguiAbi(export_table->imgui_abi(), path))
        {
            CloseNative(library);
            return nullptr;
        }
    }
    if (DISTIMGUI_HOST_SERVICES_VERSION < export_table->services_min || export_table->services_max < export_table->services_min)
    {
        std::snprintf(g_error,
                      sizeof(g_error),
                      "plugin '%s' needs host services %u..%u, this host provides %u",
                      export_table->module_id != nullptr ? export_table->module_id : path,
                      export_table->services_min,
                      export_table->services_max,
                      DISTIMGUI_HOST_SERVICES_VERSION);
        CloseNative(library);
        return nullptr;
    }

    distimgui_plugin_handle* plugin = new distimgui_plugin_handle();
    plugin->library = library;
    plugin->export_table = export_table;
    plugin->state = nullptr;
    plugin->initialised = false;
    plugin->trusted = trusted;
    plugin->disabled_after_error = false;
    plugin->reason[0] = '\0';
    plugin->status[0] = '\0';

    distimgui_plugin_info& info = plugin->info;
    info.struct_size = sizeof(info);
    info.module_id = export_table->module_id;
    info.display_name = export_table->display_name != nullptr ? export_table->display_name : export_table->module_id;
    info.module_version = export_table->module_version != nullptr ? export_table->module_version : "";
    info.compiler = export_table->compiler != nullptr ? export_table->compiler : "unknown";
    info.isolation = export_table->isolation;
    info.services_min = export_table->services_min;
    info.services_max = export_table->services_max;
    info.state = 0;
    info.last_reason = "";
    info.trusted = trusted ? 1u : 0u;
    info.disabled_after_error = 0;
    info.status_text = plugin->status;
    return plugin;
}

extern "C" void distimgui_loader_plugin_close(distimgui_plugin_handle* plugin)
{
    if (plugin == nullptr)
    {
        return;
    }
    if (plugin->initialised)
    {
        distimgui_loader_plugin_shutdown(plugin);
    }
    CloseNative(plugin->library);
    delete plugin;
}

extern "C" const distimgui_plugin_info* distimgui_loader_plugin_info(const distimgui_plugin_handle* plugin)
{
    return plugin != nullptr ? &plugin->info : nullptr;
}

extern "C" const char* distimgui_loader_plugin_manifest(const distimgui_plugin_handle* plugin)
{
    if (plugin == nullptr || plugin->export_table == nullptr || plugin->export_table->manifest_json == nullptr)
    {
        return "";
    }
    const char* manifest = plugin->export_table->manifest_json();
    return manifest != nullptr ? manifest : "";
}

extern "C" int32_t distimgui_loader_plugin_init(distimgui_plugin_handle* plugin, const distimgui_host_services* host, const char** reason)
{
    if (reason != nullptr)
    {
        *reason = "";
    }
    if (plugin == nullptr)
    {
        if (reason != nullptr)
        {
            *reason = "plugin handle is null";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    if (host == nullptr || host->struct_size < sizeof(distimgui_host_services) || host->version < plugin->export_table->services_min)
    {
        plugin->info.state = 2;
        std::snprintf(plugin->reason, sizeof(plugin->reason), "host services table is missing or incompatible");
        plugin->info.last_reason = plugin->reason;
        if (reason != nullptr)
        {
            *reason = plugin->reason;
        }
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }
    if (plugin->initialised)
    {
        if (reason != nullptr)
        {
            *reason = "plugin is already initialised";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }

    const char* plugin_reason = nullptr;
    int32_t code = DISTIMGUI_PLUGIN_ERROR;
    try
    {
        code = plugin->export_table->init(host, &plugin->state, &plugin_reason);
    }
    catch (...)
    {
        plugin->state = nullptr;
        plugin->info.state = 2;
        std::snprintf(plugin->reason, sizeof(plugin->reason), "exception in plugin init");
        plugin->info.last_reason = plugin->reason;
        if (reason != nullptr)
        {
            *reason = plugin->reason;
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    if (code != DISTIMGUI_PLUGIN_OK)
    {
        plugin->state = nullptr;
        plugin->info.state = 2;
        std::snprintf(plugin->reason, sizeof(plugin->reason), "%s", plugin_reason != nullptr ? plugin_reason : "plugin refused to start");
        plugin->info.last_reason = plugin->reason;
        if (reason != nullptr)
        {
            *reason = plugin->reason;
        }
        return code;
    }

    plugin->initialised = true;
    plugin->info.state = 1;
    plugin->info.last_reason = "";
    if (HasExport(plugin->export_table, kPluginExportAfterLoadSize) && plugin->export_table->after_load != nullptr)
    {
        if (CallExportVoid(plugin, plugin->export_table->after_load, "after_load") != 0)
        {
            plugin->info.state = 2;
            plugin->disabled_after_error = false;
            plugin->info.disabled_after_error = 0;
            if (reason != nullptr)
            {
                *reason = plugin->reason;
            }
            // Roll back a plugin whose after_load hook failed.
            try
            {
                plugin->export_table->shutdown(plugin->state);
            }
            catch (...)
            {
            }
            plugin->state = nullptr;
            plugin->initialised = false;
            return DISTIMGUI_PLUGIN_ERROR;
        }
    }
    return DISTIMGUI_PLUGIN_OK;
}

extern "C" void distimgui_loader_plugin_frame(distimgui_plugin_handle* plugin)
{
    if (plugin != nullptr && plugin->initialised && plugin->export_table->frame != nullptr)
    {
        try
        {
            plugin->export_table->frame(plugin->state);
        }
        catch (...)
        {
            MarkPluginError(plugin, "exception in plugin frame callback");
        }
    }
}

extern "C" int32_t distimgui_loader_plugin_begin_frame(distimgui_plugin_handle* plugin)
{
    if (plugin == nullptr || !plugin->initialised)
    {
        return 0;
    }
    if (HasExport(plugin->export_table, kPluginExportBeginFrameSize) && plugin->export_table->begin_frame != nullptr)
    {
        return CallExportVoid(plugin, plugin->export_table->begin_frame, "begin_frame");
    }
    return 0;
}

extern "C" int32_t distimgui_loader_plugin_frame_checked(distimgui_plugin_handle* plugin)
{
    if (plugin == nullptr || !plugin->initialised)
    {
        return 0;
    }
    if (plugin->export_table->frame != nullptr)
    {
        return CallExportVoid(plugin, plugin->export_table->frame, "frame");
    }
    return 0;
}

extern "C" int32_t distimgui_loader_plugin_end_frame(distimgui_plugin_handle* plugin)
{
    if (plugin == nullptr || !plugin->initialised)
    {
        return 0;
    }
    if (HasExport(plugin->export_table, kPluginExportEndFrameSize) && plugin->export_table->end_frame != nullptr)
    {
        return CallExportVoid(plugin, plugin->export_table->end_frame, "end_frame");
    }
    return 0;
}

extern "C" int32_t
distimgui_loader_plugin_recover(distimgui_plugin_handle* plugin, const distimgui_host_services* host, void* new_context, const char** reason)
{
    if (reason != nullptr)
    {
        *reason = "";
    }
    if (plugin == nullptr || !plugin->initialised)
    {
        return DISTIMGUI_PLUGIN_ERROR;
    }
    if (!HasExport(plugin->export_table, kPluginExportRecoverSize) || plugin->export_table->recover == nullptr)
    {
        if (reason != nullptr)
        {
            *reason = "plugin exports no recovery hook";
        }
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }
    const char* plugin_reason = nullptr;
    int32_t code = DISTIMGUI_PLUGIN_ERROR;
    try
    {
        code = plugin->export_table->recover(plugin->state, host, new_context, &plugin_reason);
    }
    catch (...)
    {
        MarkPluginError(plugin, "exception in plugin recover hook");
        if (reason != nullptr)
        {
            *reason = plugin->reason;
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    if (code != DISTIMGUI_PLUGIN_OK)
    {
        MarkPluginError(plugin, plugin_reason != nullptr && plugin_reason[0] != '\0' ? plugin_reason : "plugin recovery failed");
        if (reason != nullptr)
        {
            *reason = plugin->reason;
        }
        return code;
    }
    plugin->disabled_after_error = false;
    plugin->info.disabled_after_error = 0;
    plugin->status[0] = '\0';
    plugin->info.status_text = plugin->status;
    return DISTIMGUI_PLUGIN_OK;
}

extern "C" void distimgui_loader_plugin_shutdown(distimgui_plugin_handle* plugin)
{
    if (plugin == nullptr || !plugin->initialised)
    {
        return;
    }
    if (HasExport(plugin->export_table, kPluginExportBeforeUnloadSize) && plugin->export_table->before_unload != nullptr)
    {
        try
        {
            plugin->export_table->before_unload(plugin->state);
        }
        catch (...)
        {
            MarkPluginError(plugin, "exception in plugin before_unload hook");
        }
    }
    try
    {
        plugin->export_table->shutdown(plugin->state);
    }
    catch (...)
    {
        MarkPluginError(plugin, "exception in plugin shutdown hook");
    }
    // The plugin's tunnel tables live in the DLL that is about to be unloaded.
    if (plugin->info.module_id != nullptr)
    {
        distimgui_tunnel_unregister_module(plugin->info.module_id);
    }
    plugin->state = nullptr;
    plugin->initialised = false;
    plugin->info.state = 0;
}

// ---------------------------------------------------------------------------------------------
// isolated renderer plugins (ADR 0018)

struct distimgui_renderer_plugin_handle
{
    void* library;
    const distimgui_renderer_plugin* export_table;
    void* state;
    bool initialised;
};

extern "C" distimgui_renderer_plugin_handle* distimgui_loader_renderer_plugin_open(const char* path)
{
    if (path == nullptr)
    {
        SetError("renderer plugin path is null");
        return nullptr;
    }
    void* library = OpenNative(path);
    if (library == nullptr)
    {
        SetErrorF("cannot open renderer plugin: %s", path);
        return nullptr;
    }
    typedef const distimgui_renderer_plugin* (*export_fn)(void);
    export_fn getter = reinterpret_cast<export_fn>(SymbolNative(library, DISTIMGUI_RENDERER_EXPORT_SYMBOL));
    const distimgui_renderer_plugin* export_table = getter != nullptr ? getter() : nullptr;
    if (export_table == nullptr)
    {
        SetErrorF("plugin exports no distimgui_renderer_export_v1: %s", path);
        CloseNative(library);
        return nullptr;
    }
    if (export_table->struct_size < sizeof(distimgui_renderer_plugin) || export_table->isolation != DISTIMGUI_PLUGIN_ISOLATION_C_ABI ||
        export_table->init == nullptr || export_table->shutdown == nullptr || export_table->render_draw_data == nullptr ||
        export_table->module_id == nullptr)
    {
        SetErrorF("renderer plugin descriptor is not an isolated C-ABI plugin: %s", path);
        CloseNative(library);
        return nullptr;
    }
    if (DISTIMGUI_HOST_SERVICES_VERSION < export_table->services_min || export_table->services_max < export_table->services_min)
    {
        std::snprintf(g_error,
                      sizeof(g_error),
                      "renderer plugin '%s' needs host services %u..%u, this host provides %u",
                      export_table->module_id,
                      export_table->services_min,
                      export_table->services_max,
                      DISTIMGUI_HOST_SERVICES_VERSION);
        CloseNative(library);
        return nullptr;
    }
    distimgui_renderer_plugin_handle* plugin = new distimgui_renderer_plugin_handle();
    plugin->library = library;
    plugin->export_table = export_table;
    plugin->state = nullptr;
    plugin->initialised = false;
    return plugin;
}

extern "C" int32_t distimgui_loader_renderer_plugin_init(distimgui_renderer_plugin_handle* plugin,
                                                         const distimgui_host_services* host,
                                                         const void* native_params,
                                                         const char** reason)
{
    if (reason != nullptr)
    {
        *reason = "";
    }
    if (plugin == nullptr || host == nullptr)
    {
        if (reason != nullptr)
        {
            *reason = "renderer plugin handle or host services are null";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    const char* plugin_reason = nullptr;
    const int32_t code = plugin->export_table->init(host, native_params, &plugin->state, &plugin_reason);
    if (code != DISTIMGUI_PLUGIN_OK)
    {
        plugin->state = nullptr;
        if (reason != nullptr)
        {
            *reason = plugin_reason != nullptr ? plugin_reason : "renderer plugin refused to start";
        }
        return code;
    }
    plugin->initialised = true;
    return DISTIMGUI_PLUGIN_OK;
}

extern "C" void distimgui_loader_renderer_plugin_new_frame(distimgui_renderer_plugin_handle* plugin)
{
    if (plugin != nullptr && plugin->initialised && plugin->export_table->new_frame != nullptr)
    {
        plugin->export_table->new_frame(plugin->state);
    }
}

extern "C" void distimgui_loader_renderer_plugin_render_draw_data(distimgui_renderer_plugin_handle* plugin, const distimgui_draw_data* draw_data)
{
    if (plugin != nullptr && plugin->initialised && draw_data != nullptr)
    {
        plugin->export_table->render_draw_data(plugin->state, draw_data);
    }
}

extern "C" const char* distimgui_loader_renderer_plugin_manifest(const distimgui_renderer_plugin_handle* plugin)
{
    if (plugin == nullptr || plugin->export_table->manifest_json == nullptr)
    {
        return "";
    }
    const char* manifest = plugin->export_table->manifest_json();
    return manifest != nullptr ? manifest : "";
}

extern "C" void distimgui_loader_renderer_plugin_close(distimgui_renderer_plugin_handle* plugin)
{
    if (plugin == nullptr)
    {
        return;
    }
    if (plugin->initialised)
    {
        plugin->export_table->shutdown(plugin->state);
        plugin->initialised = false;
    }
    CloseNative(plugin->library);
    delete plugin;
}

// ---------------------------------------------------------------------------------------------
// isolated display plugins (ADR 0018, stage D)

struct distimgui_display_plugin_handle
{
    void* library;
    const distimgui_display_plugin* export_table;
    void* state;
    bool initialised;
};

extern "C" distimgui_display_plugin_handle* distimgui_loader_display_plugin_open(const char* path)
{
    if (path == nullptr)
    {
        SetError("display plugin path is null");
        return nullptr;
    }
    void* library = OpenNative(path);
    if (library == nullptr)
    {
        SetErrorF("cannot open display plugin: %s", path);
        return nullptr;
    }
    typedef const distimgui_display_plugin* (*export_fn)(void);
    export_fn getter = reinterpret_cast<export_fn>(SymbolNative(library, DISTIMGUI_DISPLAY_EXPORT_SYMBOL));
    const distimgui_display_plugin* export_table = getter != nullptr ? getter() : nullptr;
    if (export_table == nullptr)
    {
        SetErrorF("plugin exports no distimgui_display_export_v1: %s", path);
        CloseNative(library);
        return nullptr;
    }
    if (export_table->struct_size < sizeof(distimgui_display_plugin) || export_table->isolation != DISTIMGUI_PLUGIN_ISOLATION_C_ABI ||
        export_table->init == nullptr || export_table->shutdown == nullptr || export_table->begin_frame == nullptr ||
        export_table->present == nullptr || export_table->module_id == nullptr)
    {
        SetErrorF("display plugin descriptor is not an isolated C-ABI plugin: %s", path);
        CloseNative(library);
        return nullptr;
    }
    if (DISTIMGUI_HOST_SERVICES_VERSION < export_table->services_min || export_table->services_max < export_table->services_min)
    {
        std::snprintf(g_error,
                      sizeof(g_error),
                      "display plugin '%s' needs host services %u..%u, this host provides %u",
                      export_table->module_id,
                      export_table->services_min,
                      export_table->services_max,
                      DISTIMGUI_HOST_SERVICES_VERSION);
        CloseNative(library);
        return nullptr;
    }
    distimgui_display_plugin_handle* plugin = new distimgui_display_plugin_handle();
    plugin->library = library;
    plugin->export_table = export_table;
    plugin->state = nullptr;
    plugin->initialised = false;
    return plugin;
}

extern "C" int32_t distimgui_loader_display_plugin_init(distimgui_display_plugin_handle* plugin,
                                                        const distimgui_host_services* host,
                                                        const distimgui_display_plugin_desc* desc,
                                                        const char** reason)
{
    if (reason != nullptr)
    {
        *reason = "";
    }
    if (plugin == nullptr || host == nullptr)
    {
        if (reason != nullptr)
        {
            *reason = "display plugin handle or host services are null";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    const char* plugin_reason = nullptr;
    const int32_t code = plugin->export_table->init(host, desc, &plugin->state, &plugin_reason);
    if (code != DISTIMGUI_PLUGIN_OK)
    {
        plugin->state = nullptr;
        if (reason != nullptr)
        {
            *reason = plugin_reason != nullptr ? plugin_reason : "display plugin refused to start";
        }
        return code;
    }
    plugin->initialised = true;
    return DISTIMGUI_PLUGIN_OK;
}

extern "C" int32_t distimgui_loader_display_plugin_begin_frame(distimgui_display_plugin_handle* plugin)
{
    if (plugin == nullptr || !plugin->initialised)
    {
        return 1;
    }
    return plugin->export_table->begin_frame(plugin->state);
}

extern "C" void distimgui_loader_display_plugin_present(distimgui_display_plugin_handle* plugin, const distimgui_draw_data* draw_data)
{
    if (plugin != nullptr && plugin->initialised && draw_data != nullptr)
    {
        plugin->export_table->present(plugin->state, draw_data);
    }
}

extern "C" void distimgui_loader_display_plugin_size(distimgui_display_plugin_handle* plugin, int32_t* width, int32_t* height)
{
    if (width != nullptr)
    {
        *width = 0;
    }
    if (height != nullptr)
    {
        *height = 0;
    }
    if (plugin != nullptr && plugin->initialised && plugin->export_table->size != nullptr)
    {
        plugin->export_table->size(plugin->state, width, height);
    }
}

extern "C" const char* distimgui_loader_display_plugin_manifest(const distimgui_display_plugin_handle* plugin)
{
    if (plugin == nullptr || plugin->export_table->manifest_json == nullptr)
    {
        return "";
    }
    const char* manifest = plugin->export_table->manifest_json();
    return manifest != nullptr ? manifest : "";
}

extern "C" void distimgui_loader_display_plugin_close(distimgui_display_plugin_handle* plugin)
{
    if (plugin == nullptr)
    {
        return;
    }
    if (plugin->initialised)
    {
        plugin->export_table->shutdown(plugin->state);
        plugin->initialised = false;
    }
    CloseNative(plugin->library);
    delete plugin;
}
