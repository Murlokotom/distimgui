# 0011. A static composition can still load external modules as DLLs

Status: accepted
Date: 2026-12-24

## Context

V3 links everything statically. ImPlot and ImPlot3D are then compiled into the executable and cannot
be replaced or omitted at run time — which is a real limitation for analysis tools that only
sometimes need plotting.

Loading a module as a DLL requires the DLL to call Dear ImGui, and on PE a DLL imports from another
binary. With a static composition there is no runtime DLL, so the only source of those symbols is the
executable itself. V5 already proved that an executable can export its runtime (ADR 0007); the
question was whether that can be applied to a single module kind without turning the whole
composition into a plugin build.

## Decision

An option `DISTIMGUI_EXT_PLUGINS=ON` builds an otherwise static composition where the external
libraries (`imgui_ext_implot`, `imgui_ext_implot3d`) are DLLs:

- the executable links core, widgets, demo, fonts and the null renderer statically;
- it exports the runtime through a generated `.def` (same mechanism as V5, `tools/gen_def.cmake`)
  and produces an import library;
- the plugins are linked against that import library and report their own ABI hash through
  `distimgui_plugin_abi()`;
- the application loads them with `distimgui_loader_plot_open()` (ADR 0009), so no loader calls
  appear in application code.

Because the plugins need the executable's import library, the build is two-pass, exactly as V5/V6:
`tools/build_v5.cmake` with `EXE_TARGET=dist_imgui_ext_plugin_test` and
`PLUGINS_OPTION=DISTIMGUI_EXT_PLUGINS_DLLS`.

## Consequences

- A static build keeps its simplicity and gains an optional, replaceable plotting module.
- The executable gains an export table (~2.6k symbols). It has no effect on call speed.
- The plugin and the executable are lockstep through the ABI hash; a mismatch is refused at load.
- Packaging still excludes this composition (like V5/V6).
- Measured: 5 940 KB executable, 23 358 KB ImPlot plugin, 20 058 vertices rendered through the
  plugin in the `external_plugin` test.

## Alternatives

- **Keep external libraries static only.** Rejected: the user requirement is exactly to allow
  loading them at run time from a static build.
- **Turn the whole composition into V5.** Rejected: it would move fonts, the demo and the renderer
  into plugins too, which the user does not need for this case.
- **Build the executable as a DLL.** Rejected: that is V1/V4, not a static application.
