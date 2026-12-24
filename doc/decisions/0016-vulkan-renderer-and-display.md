# 0016. Vulkan is a renderer module and a display module

Status: accepted
Date: 2026-12-24

## Context

The project shipped OpenGL 3 and Direct3D 11 renderers. Vulkan differs from both in a way that the
existing contracts do not express:

- drawing needs a **command buffer** that the caller begins and ends: `render_draw_data(draw_data)`
  is not enough;
- a swap chain, a render pass and a queue are part of the frame, not of the renderer;
- the surface is created from a native window handle, which the platform module owns.

Upstream ships `imgui_impl_vulkan.cpp` in the same `backends/` directory as the others, but this
project had never copied it: the vendored tree was missing it entirely.

## Decision

### Renderer module `imgui_renderer_vulkan`

`distimgui_renderer_init(void*)` receives `distimgui_vulkan_init` (instance, physical device, device,
queue, queue family, descriptor pool or pool size, swap-chain image counts, render pass, subpass, MSAA,
allocator). The struct is C and opaque: no Vulkan type appears in a `dist/` header.

Drawing has its own entry point, because the command buffer belongs to the caller:

```c
void distimgui_vulkan_render_draw_data(void* draw_data, void* command_buffer);
void distimgui_vulkan_set_min_image_count(uint32_t min_image_count);
```

The generic `distimgui_renderer_render_draw_data()` explains this on stderr instead of silently
drawing nothing.

### Platform surface hook

`distimgui_platform_create_vulkan_surface(void* instance, void** out_surface)` is now part of the
platform contract. The platform module includes Vulkan; the application does not.

- `imgui_platform_glfw` — `glfwCreateWindowSurface()`; also accepts `create_gl_context == 0`, which is
  how a Vulkan window is requested (`GLFW_NO_API`).
- `imgui_platform_win32` — `vkCreateWin32SurfaceKHR()` on the HWND it received in `init`; it also
  stopped returning `nullptr` from `distimgui_platform_native_handle()`.

The hook is compiled only when `DISTIMGUI_BUILD_RENDERER_VULKAN=ON`, so a build without Vulkan needs
no Vulkan headers; the function still exists and returns "unsupported".

### Display module `imgui_display_glfw_vulkan`

Owns the instance, physical device, device, swap chain, render pass, descriptor pool and the frame
commands, and bundles the platform and renderer sources like `imgui_display_glfw_gl3` does (ADR 0010).
`examples/demo_display` builds against it unchanged: the demo still includes only `dist/*` and
`imgui.h`.

## Verification

- `mingw-debug-vulkan`: 13/13 tests, including `demo_display_vulkan_smoke`, which creates a real
  window, a real swap chain and renders eight frames on the machine's GPU.
- A machine without a Vulkan device reports `SKIP_RETURN_CODE 77` instead of failing.
- `module_identities` lists `distimgui.renderer.vulkan` and `distimgui.display.glfw.vulkan` with their
  capabilities and compatibility ranges.
- The vendored tree gained `imgui_impl_vulkan.{h,cpp}` from the reference tag; `vendor_integrity`
  covers it.

## Consequences

- Vulkan is opt-in (`DISTIMGUI_BUILD_RENDERER_VULKAN`, default OFF): the headers come from the Vulkan
  loader package (`mingw-w64-ucrt-x86_64-vulkan-devel` on MSYS2).
- The display and the renderer both compile `imgui_impl_vulkan.cpp`, as the GL pair does. They are not
  linked into one image; that is the price of each being self-contained.
- Multi-viewport with Vulkan needs `ImGui_ImplVulkanH_Window` per viewport; not wired yet, and the
  display rejects `viewports` for now by leaving the flag to the caller.
- Dynamic rendering (`VK_KHR_dynamic_rendering`) is plumbed in the struct but forced off until a
  caller needs it.

## Alternatives

- **Only a renderer, no display.** Rejected: the user asked for the full stack, and the contract work
  (surface hook) is the same.
- **Return the command buffer from the display to the application.** Rejected: it would leak a Vulkan
  type through `distimgui_display.h`.
- **Use the backend's `ImGui_ImplVulkanH_*` helpers as the public contract.** Rejected: they expose
  `ImVector` and Vulkan types; they stay internal to the module.
