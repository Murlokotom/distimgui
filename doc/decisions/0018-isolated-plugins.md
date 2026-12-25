# 0018. Isolated plugins share a C ABI and nothing else

Status: accepted
Date: 2026-12-25

## Context

V5/V6 plugins link the host's runtime import library, share its CRT and call `ImGui::*` directly.
That is the right trade for the project's own modules: zero-copy, direct calls, one build. It is the
wrong trade for a third-party plugin that was compiled by another compiler, with its own C++ runtime
or its own allocator: the current rules (shared CRT, exact ABI hash, "never free imgui memory in
another module") make such a plugin impossible by construction.

## Decision

Two plugin kinds, declared in the export descriptor:

- `linked` — what exists today (V5/V6/ext);
- `isolated` — a shared library that imports nothing from the host, includes no Dear ImGui header,
  and interacts through one versioned table of C function pointers (`distimgui_host_services`).

The four rules of an isolated plugin: no host imports; C ABI only; no C++ objects, exceptions or RTTI
across the boundary; no ownership transfer — whoever allocates frees. The plugin's own heap, CRT and
compiler are its business.

### Host services

`include/host/distimgui_host.h` (version 1): host memory, logging, tunnel registration, renderer
capabilities, a widget host (invisible button, text metrics, cursor), a C mirror of the draw list,
and texture create/update/destroy/draw. The implementation (`src/host_services`) wraps Dear ImGui and
the tunnel registry; an isolated plugin never sees an ImGui type.

### Plugin descriptor and manifest

A plugin exports `distimgui_plugin_export_v1()` returning a static `distimgui_plugin_export`: module
id, display name, version, compiler, isolation, accepted service range, `init/shutdown/frame` and
`manifest_json()`. The manifest is a static JSON document (`distimgui.plugin/1`) listing the widgets,
their slot kinds, arity and description, so a host without the plugin's headers can inspect it.

The loader reads the descriptor, refuses a plugin whose service range does not cover the host table,
and never compares the ABI hash for isolated plugins (they do not use the host's headers).

### Textures

A widget plugin does not need to know OpenGL, Direct3D or Vulkan. The renderer's capabilities reach it
as a structured record (`distimgui_render_caps`: backend name, pixel formats, maximum size, native
handle kind), not as a bare string. The plugin creates textures from RGBA32/Alpha8 pixels through the
host; the host feeds them to Dear ImGui's texture system and the renderer uploads them in its own
format. `draw_image` takes an opaque texture id.

A plugin whose required format or backend is missing returns `DISTIMGUI_PLUGIN_UNSUPPORTED` from
`init()` with a reason, **before registering anything**; the host marks it disabled and keeps
rendering. This is tested: a host with only Alpha8 refuses the RGBA32 gauge plugin with a clear
message and draws its own UI.

### Build and proof

`distimgui_add_isolated_plugin()` builds such a plugin with `-Wl,--no-undefined` (PE) / `-Wl,-z,defs`
(ELF), hidden visibility, one exported symbol and a static `libstdc++`/`libgcc` by default.

Proof (measured): the example `examples/plugin_isolated_gauge` compiled by GCC 16.2 and by Clang 23.1
(static C++ runtime) is loaded by the GCC-built host; neither plugin imports a host symbol; both draw
the same gauge as the host's own direct code, byte for byte (`f012db32`), and their own texture
travels through the host's texture pipeline.

## Consequences

- The shared-CRT rule stays for `linked` modules and is relaxed for isolated plugins; the CRT test
  takes an explicit exemption list from the isolated-plugin targets.
- The ABI hash keeps its meaning for linked modules; isolated plugins are governed by the services
  version and the declared capability requirements.
- A C++ helper (header-only, C++11) is provided on both sides: `sdk/distimgui_sdk.hpp` for plugin
  authors, `sdk/distimgui_client.hpp` for hosts.
- A plugin cannot use `imgui_internal.h` features (tables, docking, text input); ImPlot stays a
  linked module. An isolated renderer needs a C mirror of `ImDrawData` (stage C, planned).

## Alternatives

- **One ABI for all plugins (make everything isolated).** Rejected: zero-copy direct calls are worth
  keeping for first-party modules; the host services table would grow without bound.
- **Shared CRT and hash for everyone.** Rejected: it forbids third-party compilers and allocators,
  which is the requirement.
- **Separate process.** Deferred: the strongest isolation, but it needs shared-memory protocols and
  loses immediate-mode latency; the C ABI is the prerequisite for it anyway.
