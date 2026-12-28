#pragma once

/**
 * Minimal distimgui widget plugin used by the template project.
 *
 * The public header supports the three plugin modes selected by a compile definition:
 *
 *   - DISTIMGUI_TEMPLATE_STATIC: the static archive is linked into the executable and calls Dear
 *     ImGui directly (same compiler/CRT/ABI as the host);
 *   - DISTIMGUI_TEMPLATE_SHARED: the shared plugin DLL is linked through its import library and
 *     calls the host's shared runtime directly;
 *   - DISTIMGUI_TEMPLATE_IPLUGIN (default): the isolated DLL is loaded at runtime through the
 *     distimgui plugin loader; the same widget is executed on the host's Dear ImGui context through
 *     the host services UI tunnel and called by name through the widget tunnel.
 */

#if (defined(DISTIMGUI_TEMPLATE_STATIC) && defined(DISTIMGUI_TEMPLATE_SHARED)) ||  \
    (defined(DISTIMGUI_TEMPLATE_STATIC) && defined(DISTIMGUI_TEMPLATE_IPLUGIN)) || \
    (defined(DISTIMGUI_TEMPLATE_SHARED) && defined(DISTIMGUI_TEMPLATE_IPLUGIN))
#error "define at most one of DISTIMGUI_TEMPLATE_STATIC, DISTIMGUI_TEMPLATE_SHARED, DISTIMGUI_TEMPLATE_IPLUGIN"
#endif
#if defined(DISTIMGUI_TEMPLATE_STATIC) || defined(DISTIMGUI_TEMPLATE_SHARED)
#define DISTIMGUI_TEMPLATE_DIRECT 1
#endif
#if !defined(DISTIMGUI_TEMPLATE_DIRECT) && !defined(DISTIMGUI_TEMPLATE_IPLUGIN)
#define DISTIMGUI_TEMPLATE_IPLUGIN 1
#endif

#if defined(DISTIMGUI_TEMPLATE_DIRECT)
#include "imgui.h"
#else
#include "sdk/distimgui_client.hpp"
#endif

#if defined(DISTIMGUI_TEMPLATE_SHARED) && (defined(__GNUC__) || defined(__clang__))
#define DISTIMGUI_TEMPLATE_API __attribute__((visibility("default")))
#else
#define DISTIMGUI_TEMPLATE_API
#endif

namespace DistImGuiTemplate
{
/** Tunnel module name registered by the isolated plugin. */
inline const char* Module()
{
    return "template";
}

#if defined(DISTIMGUI_TEMPLATE_DIRECT)
/** True in the direct modes (STATIC/SHARED). */
inline bool Available()
{
    return true;
}

/** Draws the gadget in the current Dear ImGui window; returns 1 when clicks or amount changed. */
DISTIMGUI_TEMPLATE_API int Gadget(int* clicks, float* value);
#else
/** True when the isolated plugin has registered its widget table. */
inline bool Available()
{
    distimgui_signature signature = {};
    return distimgui_call_describe("template", "Gadget", &signature) == DISTIMGUI_CALL_OK;
}

/** Calls the isolated widget through the host widget tunnel. */
inline int Gadget(int* clicks, float* value)
{
    distimgui::client::Call call("template", "Gadget");
    call.i(clicks).f(value);
    int result = 0;
    if (call.exec(&result) != DISTIMGUI_CALL_OK)
    {
        return 0;
    }
    return result;
}
#endif
}  // namespace DistImGuiTemplate
