# 0024. Driver-independent texture API and Runner texture helpers

- Status: accepted
- Date: 2026-12-31

## Context

Plugins and applications need the same texture creation call regardless of whether the host renders
with OpenGL 2/3, Direct3D 11/12, Vulkan or the null renderer. Source images commonly arrive as
OpenCV-style channel orders (BGRA, BGR, RGB, single-channel) or float/16-bit buffers, while Dear
ImGui 1.93 backends consume `ImTextureFormat_RGBA32` for user textures and upload through the
`ImTextureData` frame pipeline.

## Decision

- `DISTIMGUI_TEXTURE_*` (in `dist/distimgui_render_caps.h`) defines RGBA8/RGBA32, Alpha8, BGRA8,
  RGB8, BGR8, GRAY8, RGBA32F, RGB32F, GRAY32F, RGBA16 and GRAY16. Every renderer reports
  `DISTIMGUI_TEXTURE_ALL_FORMATS` in `render_caps.pixel_formats`; the public texture API
  (`distimgui_texture_desc`: pixels pointer, width, height, format, byte size) is identical for
  all six drivers.
- The host converts the caller's buffer to RGBA32 in `texture_create`/`texture_update` and keeps
  the original format per texture for later updates. Unknown formats or formats not advertised by
  the host caps return an error; there is no silent fallback.
- `dist/distimgui_texture.h` exposes the CPU conversion separately:
  `distimgui_texture_format_bytes_per_pixel()` and `distimgui_texture_convert()` (all advertised
  source/destination formats, explicit status codes). `modules/dist_imgui_texture/texture_convert.cpp`
  is part of the runtime in every packing mode.
- Textures are still Dear ImGui user textures (`ImGui::RegisterUserTexture`); the renderer backend
  uploads them in its normal draw-data pass. Vulkan therefore performs deferred upload in
  `ImGui_ImplVulkan_UpdateTexture` from `ImGui_ImplVulkan_RenderDrawData`, never by submitting a
  queue operation from the host helper. OpenGL/D3D renderers use the same `ImTextureData` path.
- `distimgui::Runner` is the single C++ helper and exposes `CreateTexture(pixels, width, height,
  format, &error)`, `UpdateTexture(id, pixels, bytes, &error)`, `DestroyTexture(id)` and
  `DrawImage(id, x0, y0, x1, y1, u0, v0, u1, v1, tint)`. The opaque `distimgui_texture_id` is
  usable through host services `draw_image`/`draw_mesh` and drawn through Dear ImGui.
- Shader/uniform abstractions are out of scope for this version.

## Consequences

- All drivers share one tested format/conversion path; renderer capabilities stay uniform.
- Update buffers must keep the format used at creation; passing another format's byte count is
  rejected. Callers that need a different encoding use `distimgui_texture_convert()` first.
- Copying to RGBA32 costs one CPU pass at create/update; backends receive the single format they
  expect.
