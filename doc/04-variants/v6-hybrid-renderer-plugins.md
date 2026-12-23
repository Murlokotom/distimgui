# V6 — static runtime and periphery, renderers as plugins

Status: implemented (stage S6)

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

## 3. Verification (measured)

| Check | Result |
|---|---|
| `v6_smoke` | passes: hidden GLFW window, GL 3.2 core context, plugin resolved, 8 frames rendered, clean shutdown |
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
