// Backend registration shim, compiled once per backend. The build renames the display entry
// points (and for a combined backend plugin also the platform/renderer entry points) with macros;
// this file publishes them to the runtime registry.

#include "dist/distimgui_backend.h"
#include "dist/distimgui_display.h"

#if !defined(DISTIMGUI_BACKEND_ID)
#error "DISTIMGUI_BACKEND_ID must be defined for backend_register.cpp"
#endif

#if defined(_WIN32)
#define DISTIMGUI_BACKEND_PLUGIN_API __declspec(dllexport)
#else
#define DISTIMGUI_BACKEND_PLUGIN_API __attribute__((visibility("default")))
#endif

namespace
{
const distimgui_backend_fns kBackendFns = {
    DISTIMGUI_BACKEND_ID,
    &distimgui_display_create,
    &distimgui_display_new_frame,
    &distimgui_display_present,
    &distimgui_display_size,
    &distimgui_display_run,
    &distimgui_display_destroy,
    &distimgui_display_screenshot,
    &distimgui_display_screenshot_rgba,
    &distimgui_display_set_fullscreen,
    &distimgui_display_is_fullscreen,
};
const int g_backend_registered = distimgui_backend_register(&kBackendFns);
}  // namespace

#if defined(DISTIMGUI_BACKEND_PLUGIN)
extern "C" DISTIMGUI_BACKEND_PLUGIN_API int DISTIMGUI_BACKEND_ANCHOR(void)
{
    return g_backend_registered;
}
#else
// In SINGLE_STATIC builds the linker must pull this object out of the archive so that the
// registration above runs; the build adds --undefined for this symbol.
extern "C" int distimgui_backend_register_builtin(void)
{
    return g_backend_registered;
}
#endif
