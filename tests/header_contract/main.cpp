// The public contract must be usable from C++11, which is the floor we advertise (ADR 0015).
// This translation unit includes every published header and touches the C entry points, so a
// C++14/17/20 construct in a header breaks the build of the floor configuration.

#include "custom/distimgui_custom_widgets.h"
#include "dist/distimgui_demo.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_fonts.h"
#include "dist/distimgui_implot.h"
#include "dist/distimgui_implot3d.h"
#include "dist/distimgui_module.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_renderer_dx11.h"
#include "dist/distimgui_renderer_null.h"
#include "loader/distimgui_loader.h"
#include "tunnel/distimgui_tunnel.h"
#include "tunnel/distimgui_tunnel_imgui.h"

#include "imgui.h"

#include <cstdio>

#if __cplusplus < 201103L
#error "the distributed_imgui public contract requires C++11"
#endif

namespace
{
// A compile-time assertion that the structs the ABI depends on stayed plain aggregates.
void CheckLayouts()
{
    // The layout is part of the ABI: kind/count/value/capacity/reserved, pointer-sized value.
    static_assert(sizeof(distimgui_arg) == 4 * sizeof(uint32_t) + sizeof(void*),
                  "distimgui_arg layout changed");
    static_assert(DISTIMGUI_ABI_VERSION >= 2, "identity requires ABI contract 2 or newer");
}
} // namespace

int main()
{
    CheckLayouts();

    if (distimgui_abi_hash() == nullptr || distimgui_abi_hash()[0] == '\0')
    {
        std::fprintf(stderr, "no ABI hash\n");
        return 1;
    }

    // A missing declaration is never valid: the checker must reject it instead of allowing it.
    const char* reason = nullptr;
    if (distimgui_compat_check(nullptr, 0, 0, 0, &reason) == 0)
    {
        std::fprintf(stderr, "a null compatibility entry was accepted\n");
        return 2;
    }

    distimgui_call* call = distimgui_call_begin("imgui", "Button");
    if (call == nullptr)
    {
        std::fprintf(stderr, "cannot create a call\n");
        return 3;
    }
    distimgui_call_end(call);

    std::printf("header contract: C++%ld ok\n", static_cast<long>((__cplusplus / 100) % 100));
    return 0;
}
