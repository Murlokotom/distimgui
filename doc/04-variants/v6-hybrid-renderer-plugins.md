# V6 — static runtime and periphery, renderers as plugins

Status: implemented (stage S6)

Practical instructions (flags, artifacts, consumer recipes): [../10-build-variants-guide.md](../10-build-variants-guide.md).

Everything is linked statically except the renderers. This is the pragmatic hybrid: the graphics
driver is the only thing that genuinely benefits from being swappable at deployment time, and it is
also the module with the cleanest boundary (public API only, `01-source-map.md` section 4).

## 1. Composition

```
dist_imgui_v6_smoke.exe        runtime + demo + fonts + platform + external libraries (static)
   exports the runtime  --->   libimgui_renderer_gl3.dll
                               libimgui_renderer_dx11.dll
```

The executable's import is resolved at run time; the plugins import the runtime from the executable
(same mechanism as V5, ADR 0007).

## 2. Build

V6 needs the same bootstrap as V5, with a different executable target:

```bash
cmake -DSOURCE_DIR=<repo> -DPRESET=mingw-debug-v6 \
      -DEXE_TARGET=dist_imgui_v6_smoke \
      -DPLUGINS_OPTION=DISTIMGUI_V6_PLUGINS \
      -P tools/build_v5.cmake
```

Pass 1 links the executable and generates `runtime_exports.def` (2446 symbols) plus the import
library; pass 2 links the renderer plugins against it.

## 2a. The hot-swap demo

`examples/backend_switch_demo` is the executable of this composition and the "ultimate" test:

- one window created by the platform module itself (ADR 0008), one Dear ImGui context, both backends attached to it
  (an OpenGL 3.2 core context and a Direct3D 11 swap chain);
- a **driver combobox** plus a **Reload** button: shutting down the old renderer plugin, unloading
  it, loading the other one and reinitialising in place;
- checkboxes that **load and unload** the ImPlot 1.1 and ImPlot3D 0.5 plugins, showing their demo
  windows while loaded.

`DISTIMGUI_SWITCH_SMOKE=1` runs a scripted pass (GL frames → DX11 → GL → load both plot modules →
unload) and is registered as the `switch_smoke` test.

Two implementation notes that cost time:

1. The platform backend is re-initialised together with the renderer. Renderer backends take part in
   the platform viewport data; without re-init the main viewport keeps a stale handle and
   `ImGui_ImplGlfw_UpdateMouseData` crashes inside `glfwGetWindowAttrib`.
2. The OpenGL context must be current when the GL3 plugin initialises, otherwise its loader cannot
   resolve the entry points (`Failed to initialize OpenGL loader!`).

A Win32-native variant was attempted first and abandoned: the Win32 backend asserts
"Platform init didn't setup main viewport" for this pattern, while the GLFW backend works.

## 3. Verification (measured)

| Check | Result |
|---|---|
| `switch_smoke` | passes: renders with OpenGL, switches to Direct3D 11, switches back, loads/implements ImPlot and ImPlot3D demos, unloads everything, exit 0 |
| plugin ABI | the plugin reports the hash it was built against and the executable compares it |
| artifacts | `dist_imgui_v6_smoke.exe` 6 004 KB, `libimgui_renderer_gl3.dll` 272 KB, `libimgui_renderer_dx11.dll` 298 KB |

The smoke test checks the real thing rather than a call chain: it creates an OpenGL context, lets
the plugin render into it and only then reports success.

## 4. Why this variant matters

- A driver update or a fallback renderer (DX11 vs OpenGL) can be shipped as a file replacement
  without relinking the application.
- The application keeps direct, fast access to Dear ImGui (no table indirection for the 600+ API
  functions, unlike V5).
- Only the renderer pays the plugin cost, and renderer calls are per-frame, not per-widget.

## 5. Limitations

- Two-pass build, like V5.
- The renderer plugin must be ABI-locked to the executable; the hash is checked at load.
- No interactive demo for V6 yet: the smoke test renders headlessly. The GLFW/DX11 demos stay in
  their own variants.
- Platform modules stay static; a swappable platform would need the full V5 treatment.
