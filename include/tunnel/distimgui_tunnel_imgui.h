#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

    /* Registers the Dear ImGui table of the widget tunnel (ADR 0012) and installs the registry as
     * the client backend. The table is generated from imgui.h by tools/gen_tunnel.py, so it cannot
     * drift away from the header the modules were compiled against.
     *
     * Call once after the context exists and before the first distimgui_call_*. Calling it twice is
     * harmless: registration replaces the previous table. */
    void distimgui_tunnel_register_imgui(void);

#ifdef __cplusplus
}
#endif
