# 0010. A display module hides the graphics stack

Status: accepted
Date: 2026-12-24

## Context

Even with the platform module owning the window (ADR 0008), an application still needs GLFW/D3D11
headers to create a context, clear the framebuffer and swap. The hot-swap demo proved how much that
costs: two graphics APIs, two context lifetimes and a device/swap-chain setup inside application
code.

hello_imgui solves this by making the backend own everything: the application describes what it
wants and never sees a graphics API.

## Decision

A new module kind, **display**, bundles a platform module, a renderer module and the window:

```c
int  distimgui_display_create(const distimgui_display_desc*, distimgui_display** out);
int  distimgui_display_new_frame(distimgui_display*);   /* events + platform/renderer new frame */
void distimgui_display_present(distimgui_display*);     /* submits and presents the drawn frame */
void distimgui_display_size(const distimgui_display*, int* w, int* h);
int  distimgui_display_run(distimgui_display*, distimgui_ui_frame frame, void* user);
void distimgui_display_destroy(distimgui_display*);
```

Both usage styles are supported, as requested: explicit frames (`new_frame` → app draws →
`present`) and a module-owned loop (`run` with a UI callback). `frame` may be null, which is what
the smoke test uses.

The header contains no OpenGL, Direct3D, GLFW or Win32 type. Implemented:

- `imgui_display_glfw_gl3` — window + GL context + GLFW platform + OpenGL3 renderer;
- `imgui_display_win32_dx11` — Win32 window + Direct3D 11 device and swap chain + Win32 platform +
  DX11 renderer.

Both are exercised by the same demo source (`examples/demo_display`), which includes only `dist/*`
and `imgui.h`: `demo_display_smoke` and `demo_display_dx11_smoke`.

Separate platform and renderer modules remain: an application that must embed Dear ImGui into its
own window keeps building the frame loop by hand and needs their API.

## Consequences

- `examples/demo_display` includes only `dist/*` and `imgui.h` — measured: no GL, DX or GLFW header.
- The display module is also shipped as a V5 plugin, so the facade can offer it dynamically.
- One display per process: the platform module owns a single window, so `create` refuses a second
  one instead of silently misbehaving.
- A display module duplicates its platform and renderer sources inside its binary. That is
  deliberate: it is what makes the bundle self-contained, and the copies are compiled from the same
  files.
- Multi-viewport is a display property (`desc.viewports`), not something the application configures.

## Alternatives

- **Let the application keep the GL/DX setup.** Rejected: it is the problem being solved.
- **Merge platform and renderer into one module permanently.** Rejected: an application that
  embeds into its own window or drives the loop itself still needs them separately (ADR 0004).
- **Expose the native window handle to the application.** Not exposed; `distimgui_platform_*` does
  that for embedders, the display API does not.
