# 0008. The platform module owns the window

Status: accepted
Date: 2026-12-24

## Context

Until now the application created the window and its graphics context and passed a handle to
`distimgui_platform_init()`. That kept the modules ignorant of windowing, but it made the
"swap the renderer" case awkward: the application had to know how to create both an OpenGL context
and a Direct3D swap chain, and the platform module could not decide anything about the surface.

hello_imgui solves this the other way round: the backend owns the window, and the application only
describes what it wants. That is also what makes a renderer genuinely swappable — the module, not
the application, is responsible for the surface.

A Win32-native attempt at the hot-swap demo also showed the cost of the old split: the Win32 backend
asserted "Platform init didn't setup main viewport" when driven that way, while the backend that
owns the window (GLFW) had no such problem.

## Decision

The platform contract gains window ownership:

| Function | Meaning |
|---|---|
| `distimgui_platform_window_create(desc)` | creates the window (and a GL context when requested) |
| `distimgui_platform_native_handle()` | native handle (HWND on Win32) for renderers that need a surface |
| `distimgui_platform_poll_events()` | pumps events, returns non-zero when the window should close |
| `distimgui_platform_make_context_current()` | makes the window's GL context current |
| `distimgui_platform_get_framebuffer_size()` | framebuffer size in pixels |
| `distimgui_platform_swap_buffers()` | presents the window |
| `distimgui_platform_window_destroy()` | destroys the window |

`distimgui_platform_init(nullptr, ...)` then initialises the backend for the window the module
already owns. The old form (passing an existing window) keeps working, so every existing demo and
test is unaffected.

Implementation today: `imgui_platform_glfw` owns the window. `imgui_platform_win32` consumes an
existing HWND and returns an error from `window_create()` — documented, not silently ignored.

## Consequences

- A renderer can be swapped without the application managing two graphics contexts; it only asks
  the platform for the native handle.
- The window description is a plain struct, so it can grow (visibility is already there for
  headless runs) without breaking callers.
- The platform module now owns GLFW lifetime: `glfwInit`/`glfwTerminate` happen inside `create` /
  `destroy`.
- Two implementations coexist (owning and consuming), and the contract says so explicitly.
- The hot-swap demo no longer includes any GLFW header: it is written against `dist/*` only.

## Alternatives

- **Renderer owns the window** (closest to hello_imgui's "backend" bundling). Rejected: it merges
  platform and renderer, which ADR 0004 deliberately separated.
- **Keep the application-owned window.** Rejected: it forces every driver switch to be an
  application-level operation and leaks the toolkit into the host.
- **Abstract the surface behind a renderer-specific interface.** Rejected: more machinery for the
  same result; the native handle plus the presentation primitives are enough.
