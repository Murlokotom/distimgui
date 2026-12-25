# 16. Isolated plugins

An **isolated plugin** is a shared library loaded with `LoadLibrary`/`dlopen` that shares nothing
with the host but a C ABI: it may be compiled by another compiler, link its own C++ runtime, use its
own allocator and include no Dear ImGui header. It draws through a table of host services and
publishes what it offers in a static JSON manifest.

Normative decision: [ADR 0018](decisions/0018-isolated-plugins.md).

## 1. The four rules

1. **No imports from the host.** The plugin's import table contains only system libraries and its
   own runtime — never the host executable, a distimgui module or Dear ImGui. On PE the build enforces
   `-Wl,--no-undefined`, on ELF `-Wl,-z,defs`; a test reads the import table of the built plugin.
2. **C ABI only.** `extern "C"`, fixed-width integers, no `bool`/enum/bitfields in structs, structs
   passed by pointer, `struct_size` + version in every extensible type, no floating-point return
   values, `static_assert` on sizes and offsets in both host and plugin headers.
3. **No C++ across the boundary.** No `std::string`/`std::vector`, no exceptions, no RTTI, no
   `FILE*`/`errno`/locale. The plugin catches its own errors and returns a status code.
4. **No ownership transfer.** Whoever allocated frees. A plugin allocates in its own heap (any
   allocator); the host allocates in its own. Strings and buffers passed into the plugin are
   borrowed for the duration of the call.

| Level | Links against host | Compiler | Dear ImGui |
|---|---|---|---|
| `linked` (V5/V6/ext plugins today) | import library, shared CRT | the same | host's context, direct `ImGui::*` calls |
| **`isolated`** (this document) | nothing | any | host's context, through host services |
| `process` (future) | nothing | any | host's context, through shared memory |

## 2. Host services

`include/host/distimgui_host.h` declares one versioned table (`DISTIMGUI_HOST_SERVICES_VERSION`):

| Group | Functions |
|---|---|
| memory of the host | `alloc`, `free`, `log` |
| tunnel | `tunnel_register` — publishes the plugin's widget table into the host registry |
| capabilities | `get_render_caps` |
| widget host | `invisible_button`, `is_item_hovered`, `is_item_active`, `get_cursor_screen_pos`, `get_content_region_avail`, `calc_text_size`, `get_frame_height`, `color_u32`, `dummy` |
| drawing | `draw_rect_filled`, `draw_rect_filled_multi_color`, `draw_rect`, `draw_line`, `draw_circle_filled`, `draw_text`, `draw_path_arc_to`, `draw_path_stroke`, `push_clip_rect`, `pop_clip_rect`, `draw_image` |
| textures | `texture_create`, `texture_update`, `texture_destroy` |
| input (v2) | `io_add_mouse_pos`, `io_add_mouse_button`, `io_add_mouse_wheel`, `io_add_key`, `key_from_name`, `io_add_input_chars`, `io_set_display_size`, `textures_processed` |
| frame scale (v3) | `io_set_framebuffer_scale` — logical `DisplaySize` times the scale gives the framebuffer size (fractional DPI) |
| own-UI plugins (v4) | `io_get_state` (snapshot: focus, display size and scale, time, mouse, buttons, wheel, 256 key-down flags from `ImGuiKey_NamedKey_BEGIN`, queued UTF-8 text), `io_get_clipboard`, `io_set_clipboard`, `draw_mesh` (appends a triangle mesh with a host texture and clip rect to the current host draw list; 16-bit-indexed hosts have room for 65535 relative vertices) |
| UI tunnel (v5) | `host->ui` points to `distimgui_ui_tunnel` (`include/host/distimgui_ui_tunnel.h`, version 4, 195 calls): frame-state snapshot for widgets that read `ImGuiIO`/`ImGuiStyle`/`ImFont`/`ImGuiWindow` fields (version 4 adds config/backend flags, key shift, active id, window scroll/work rect/decoration sizes), child windows, popups, menus, `Begin`/`End` windows, buttons, text widgets, layout/window setup, input queries, draw-list primitives (polylines, channels, convex/concave polygons, ellipses, filled triangles, text with an explicit font), font registration (`font_add_from_memory`, `push_font_id`), font metrics (`font_calc_text_size`, `font_calc_word_wrap_position`, `get_font_baked_ascent`, `get_font_atlas_texture`), host window state storage (`state_get_*`/`state_set_*`), combos, tab bars/items, tables, collapsing headers, selectables, groups/indent, tooltips, links, `input_text_with_hint`, item interaction (`button_behavior`, `item_add`, active-id helpers), `render_arrow`, `error_log`, a full `ImGuiStyle` copy, and value-based input widgets (`checkbox`, `input_float`, `input_int`, `drag_int`, `drag_float_n`, `color_picker4`, `menu_item`, host-owned `input_text`/`input_text_result`). Every call runs on the host's own Dear ImGui context during the host's frame. A third-party widget plugin compiles the unmodified widget source against Dear ImGui headers for types and enums only and implements its `ImGui::` calls through this table; no Dear ImGui source is compiled into the plugin |

The host side lives in `src/host_services` (`dist_imgui_host_services`): it wraps Dear ImGui and the
tunnel registry. The capabilities record itself is declared in `include/dist/distimgui_render_caps.h`;
every linked renderer module exports `int distimgui_renderer_caps(distimgui_render_caps*)` (declared in
`include/renderer/distimgui_renderer_caps.h`, outside `dist/` so the facade does not forward it), and an
application publishes it with one call: `distimgui_renderer_caps(&caps);
distimgui_host_services_set_render_caps(&caps);`. The application calls `distimgui_host_services_set_render_caps()` once it knows its
renderer and `distimgui_host_services_poll()` after each frame (releases textures the renderer has
destroyed).

## 3. Plugin export and manifest

`include/host/distimgui_plugin.h`: a plugin exports one symbol, `distimgui_plugin_export_v1`,
returning a static `distimgui_plugin_export`:

```c
const distimgui_plugin_export* distimgui_plugin_export_v1(void);
```

It carries `module_id`, `display_name`, `module_version`, `compiler`, `isolation`, the accepted
`services_min..services_max`, `init(host, &state, &reason)`, `shutdown(state)`, optional `frame(state)`
and `manifest_json()`.

The loader (`distimgui_loader_plugin_open` / `_init` / `_frame` / `_shutdown` / `_close`) reads the
descriptor, refuses a plugin whose `services_min` is newer than the host's table, and reports the
plugin's state. The table is append-only (`struct_size` covers the new fields), so an older plugin
whose `services_max` is below the host's version still loads: a v3 plugin works with a v5 host, a v5
plugin is refused by a v4 host. The ABI hash is **not** compared for isolated plugins: they do not use
the host's headers.

`manifest_json()` returns a static UTF-8 JSON document (`"schema": "distimgui.plugin/1"`) that lists
the widgets, their slot kinds, arity and description, plus capabilities and requirements:

```json
{
  "schema": "distimgui.plugin/1",
  "module_id": "acme.gauge", "compiler": "clang 23.1.5", "isolation": "c-abi",
  "services": {"min": 1, "max": 1},
  "requirements": {"texture_format": "RGBA32"},
  "widgets": [
    {"module": "acme", "name": "Gauge", "slots": ["str", "float", "vec2", "vec4"],
     "min_args": 1, "max_args": 4, "returns": "int", "description": "..."}
  ]
}
```

A host without the plugin's headers reads this to show what the plugin offers; the tunnel's binary
table is the callable form of the same information (`distimgui_call_describe`).
`include/sdk/distimgui_manifest.hpp` is a small header-only JSON reader (C++11) that turns the manifest
into `distimgui::manifest::Document` (widgets with slot lists and arity, capabilities, requirements);
the isolated-plugin tests use it instead of string matching.

## 4. Textures and capabilities

A widget plugin never sees OpenGL, Direct3D or Vulkan handles. Two separate things are involved:

| Layer | Who knows it | What crosses the boundary |
|---|---|---|
| **pixel format** (RGBA32, Alpha8) | the host's texture system | `DISTIMGUI_TEXTURE_*` bitmask in `distimgui_render_caps.pixel_formats` |
| **native handle** (GLuint, ID3D11ShaderResourceView*, VkDescriptorSet) | only the renderer module | nothing; the plugin receives an opaque `distimgui_texture_id` |

The flow:

1. The renderer module knows what it can upload. The application publishes it with
   `distimgui_host_services_set_render_caps()`: backend name, pixel formats, maximum size, native
   handle kind, flags.
2. A plugin that draws its own images creates them from pixels through `host->texture_create()`.
   The host wraps the pixels in an `ImTextureData`, registers it with Dear ImGui's texture system
   (1.92+), and the renderer uploads it in whatever native format the backend needs. `draw_image()`
   takes the opaque id.
3. A plugin that already owns a GPU texture must check `caps.native_texture_kind` against what it
   can produce; if the host's renderer is a different backend, it cannot use that texture.

A **string is enough to name the backend** (`caps.backend` = `"opengl3"`, `"d3d11"`, `"vulkan"`,
`"null"`), but not to describe what it can do. That is why capabilities are a structured record,
not a string.

### When the host cannot run the plugin

`init()` checks `get_render_caps()` **before registering anything** and returns
`DISTIMGUI_PLUGIN_UNSUPPORTED` with a static reason:

```
refused as expected: RGBA32 textures are not supported by this host's renderer
```

The loader marks the plugin disabled (`info->state == 2`, `info->last_reason`), the host logs it and
keeps rendering its own UI. The plugin's widgets are not registered, so a call to them returns
`DISTIMGUI_CALL_UNKNOWN_FUNCTION`. Nothing crashes. If the host later gains the capability (for
example after switching renderers) it may call `init()` again.

## 5. C++ helpers

- `include/sdk/distimgui_sdk.hpp` — plugin side, header-only, C++11: `distimgui::sdk::Host` wraps
  the services table (`host.rect_filled(...)`, `host.text(...)`, `host.texture_create_rgba(...)`),
  `distimgui::sdk::Manifest` builds the JSON with escaping and slot lists.
- `include/sdk/distimgui_client.hpp` — host side, header-only, C++11: `distimgui::client::Call`
  builds and executes a tunnel call (`call.str("gauge").f(&v).v2(size).v4(color); call.exec(&clicked)`).

Neither helper is required; they only make the C ABI pleasant to use.

## 6. Build and verification

`distimgui_add_isolated_plugin(target SOURCES ...)` in `cmake/DistImguiModule.cmake` builds a plugin
that links nothing from the project, with a static `libstdc++`/`libgcc` by default and hidden
visibility plus one exported entry point on ELF.

The example is `examples/plugin_isolated_gauge` (module `acme.gauge`): a `Gauge` widget whose
geometry matches the in-tree `example_gauge`, a `TextureBadge` that creates an 8x8 RGBA32 texture
through the host, and a `Bump` widget that increments an integer argument in place (in/out
write-back). Tests (`ctest -R isolated`):

| Test | What it proves |
|---|---|
| `isolated_plugin` | the plugin opens, reports its identity and manifest; a host without RGBA32 is refused with a reason and keeps rendering; the tunnelled gauge hashes **identically** to the host's direct gauge (`f012db32`); the plugin's texture appears in the frame's texture list |
| `isolated_plugin_no_host_imports` | the plugin's import table has no `imgui`, `dist_imgui` or host executable entry |
| foreign compiler (`tools/check_foreign_plugin.cmake`, run by CI) | the same source compiled by **clang++** with static libstdc++ loads into the **gcc**-built host, passes the same checks and produces the same hash |

Measured: GCC 16.2 host + Clang 23.1 plugin, same `f012db32`; plugin imports only `KERNEL32.dll`,
`api-ms-win-crt-*.dll` and `libwinpthread-1.dll`.

## 7. Isolated renderer plugins

A renderer plugin owns the graphics API and includes no Dear ImGui header. The host hands it a C
mirror of the rendered frame, `include/host/distimgui_draw_data.h`:

```c
typedef struct distimgui_draw_data {
    const distimgui_draw_list* lists;   uint32_t list_count;
    const distimgui_texture_update* textures; uint32_t texture_count;
    float display_pos[2], display_size[2], framebuffer_scale[2];
} distimgui_draw_data;
```

- each list carries vertices (`pos[2]`, `uv[2]`, `color`), indices (16 or 32 bit, `index_size`),
  and commands (`elem_count`, offsets, `clip_rect`, opaque `texture_key`, `has_callback`);
- each texture update says create / update / destroy with format, size and full pixel data, keyed
  by the same `texture_key` the commands use;
- user callbacks are host function pointers and cannot be called by a foreign plugin: a command
  with `has_callback != 0` is not renderable by an isolated renderer.

The host fills it with `distimgui_host_services_capture_frame()` right after `ImGui::Render()`;
all pointers are host memory valid until the next frame. The plugin contract is
`include/host/distimgui_renderer_plugin.h` (symbol `distimgui_renderer_export_v1`:
`init(host, native_params)`, `shutdown`, `new_frame`, `render_draw_data(state, &mirror)`,
`manifest_json`), loaded through `distimgui_loader_renderer_plugin_open/_init/_render/_close`.

Verified headlessly (`tests/isolated_renderer`): a record renderer plugin, compiled without any
Dear ImGui header, digests the mirror and writes it to a file; the host computes the same digest
from `ImDrawData` and the texture list. The digests are equal (`bfd30646`), including the first
frame's font-atlas and user-texture pixel data.

### The GL3 renderer plugin

`examples/plugin_isolated_renderer_gl3` is a real renderer: its own WGL entry-point loader, its own
GLSL 150 shader pair and pipeline state, no Dear ImGui header and no host import. The host creates a
GL context (a hidden GLFW window in the test), clears the target and hands it the mirror; the plugin
uploads textures from the update list, sets scissor rectangles per command and draws.

`tests/isolated_renderer_gl3` renders the same frame twice into the same window — once with the
in-tree `imgui_renderer_gl3`, once with the isolated plugin loaded through `dist_imgui_loader` — and
hashes the framebuffer:

```
framebuffer 320x240: in-tree 59e7389a plugin 59e7389a
isolated gl3 renderer: ok
```

The frame contains text (font atlas), a button, a translucent rectangle (blending) and a user
texture created through `texture_create`. The same plugin compiled by clang++ gives the same hash
(`tools/check_foreign_plugin.cmake`). The application sets `ImGuiBackendFlags_RendererHasTextures`
itself, because an isolated renderer cannot touch `ImGuiIO`.

## 8. Isolated display plugins

A display plugin owns the window, the input events and the graphics context and renderer, and
includes no Dear ImGui header. It cannot touch `ImGuiIO` directly, so the host services table
(version 2) carries an input group: mouse position and buttons, wheel, key events by
platform-neutral name (`key_from_name("A")`, `"Enter"`, `"F5"` — the host owns the key enum), UTF-8
text, `io_set_display_size`, and `textures_processed` (a renderer that is a display plugin tells the
host it applied the texture updates of the last frame).

The contract is `include/host/distimgui_display_plugin.h` (symbol `distimgui_display_export_v1`):

```c
int32_t (*init)(host, const distimgui_display_plugin_desc* desc, void** state, const char** reason);
int32_t (*begin_frame)(state);                  /* events + input + context current; non-zero = close */
void    (*present)(state, const distimgui_draw_data* frame);
void    (*size)(state, int32_t* width, int32_t* height);
```

The application keeps control of the frame: `begin_frame()` → `ImGui::NewFrame()` / UI /
`ImGui::Render()` → `capture_frame()` → `present()`. It sets
`ImGuiBackendFlags_RendererHasTextures` itself, because an isolated plugin cannot touch `ImGuiIO`.

`examples/plugin_isolated_display_glfw_gl3` is such a plugin: GLFW window and OpenGL 3.2 core
context, GLFW key/char/scroll callbacks translated to the input services, and the isolated GL3
renderer (the stage C-2 plugin source compiled into the same library, reached through its own
export). It imports only `glfw3.dll`, `opengl32.dll` and system libraries.

`tests/isolated_display_glfw_gl3` runs the plugin in a host that links neither GLFW nor OpenGL:

```
display: 320x240
texture updates: frame 0 = 2, frame 1 = 0
isolated display: ok
```

It checks the size through `io_set_display_size`, mouse position and key names through the input
services, that the plugin reports textures processed (frame 1 carries no updates), and that the
plugin imports no host library. The same plugin compiled by clang++ passes the same test in the
GCC-built host.

## 9. Process isolation (stage E, implemented in 0.2)

The C ABI boundary protects the host from incompatible compilers and allocators, but a plugin still
runs inside the host process: a crash or a wild write takes the host down, and the plugin can read
the host's memory. If an untrusted or unstable plugin is ever required, the next step is a separate
process:

- **Broker executable** `distimgui_plugin_host.exe` loads the plugin (same isolated contracts as
  A–D) and exposes the same export descriptors to the main process. The main process opens the
  broker exactly as it opens a plugin today; the loader does not know the difference.
- **Transport:** two shared-memory ring buffers with versioned headers
  (`distimgui_ipc_header { magic, version, sizes, offsets, capabilities }`), one for host→plugin
  calls and input events, one for plugin→host results and draw commands, plus a control channel for
  lifecycle. Records are fixed-size PODs with offsets instead of pointers; strings are length-prefixed
  UTF-8; textures travel as shared pixel blobs referenced through a handle table.
- **Frame protocol:** the host writes call records (module, function, typed slots) and input events;
  the broker executes them against a shim that forwards the host services, and emits draw commands
  (the same commands as the C frame mirror) back. The host replays them into its own draw list, so
  the rendered result stays comparable by the existing golden hashes.
- **Failure handling:** a heartbeat and ring timeouts; when the broker dies or stalls, the host marks
  the plugin disabled with a reason and keeps rendering — the same state machine as an unsupported
  plugin.
- **What it is not:** a security sandbox. Process isolation protects against crashes and accidental
  corruption; restricting what the plugin may do (files, network) needs OS mechanisms (job objects,
  AppContainer, seccomp) on top.

Staging: E-1 broker + widget calls over shared memory (the gauge plugin drawn through IPC with the
same hash); E-2 renderer and display over IPC; E-3 crash/restart tests and optional sandboxing.

**E-1 is implemented** (Windows):

- `src/broker` — `distimgui_broker.exe`: loads the isolated widget plugin with `dist_imgui_loader`,
  serves its host services through a shim (drawing is buffered as commands; cursor, invisible
  button, text metrics, colour and textures are INTERACT round trips to the host) and forwards
  calls by name through the broker's own tunnel registry.
- `include/host/distimgui_broker_protocol.h` — fixed-size POD wire format (call with typed args by
  value, interaction request/reply, drawing commands, response) in one 64 KiB shared-memory block
  and two named events.
- `include/host/distimgui_broker.h`, `src/broker_client` — host client: starts the broker, answers
  its interaction queries against the host's Dear ImGui and replays the returned commands through
  the host services.
- `tests/broker_gauge` — the host draws the gauge directly for 8 frames, then calls the plugin in
  the broker process for 8 frames: `broker: process 21640 (host 28732)`, hashes `0a61aa8b` both.

**E-2 is implemented** (Windows): the broker can host an isolated **display** plugin (window, input,
GL3 renderer). The protocol gained `FRAME_BEGIN` (the broker calls `display->begin_frame()`, collects
the input the plugin fed through the shim's `io_*` services and returns it: mouse, buttons, wheel,
keys, text, display size and scale, close request) and `FRAME_PRESENT` (the host serializes the C
frame mirror and texture updates into a second 8 MiB shared block with offsets instead of pointers;
the broker rebuilds `distimgui_draw_data` over the block and calls `display->present`). The host
client applies the input through `io_add_*` and, after present, marks textures processed.
`tests/broker_display` runs a host that links neither GLFW nor OpenGL: `broker: process 8624 (host
30948)`, `texture updates: frame 0 = 2, frame 1 = 0; frames presented 6`.

**E-3 is implemented** (Windows): crash detection and restart, in/out argument write-back.

- Every wait in the host client watches both the reply event and the broker process handle
  (`WaitForMultipleObjects`). When the broker dies, the pending call returns at once with
  `DISTIMGUI_BROKER_STATUS_DEAD` (-3) instead of waiting for the 15 s timeout;
  `distimgui_broker_alive()` reports the state.
- `distimgui_broker_restart()` shuts down the old process if it is still alive, releases the shared
  memory and events, starts a fresh broker with the same plugin, caps and display descriptor and
  initialises the plugin again. For a display broker the fresh renderer has never seen the host's
  textures, so the restart calls `distimgui_host_services_invalidate_textures()`: the next captured
  frame carries every texture as a full create.
- Scalar and vector arguments are copied back from the response (`out_args`), so in/out parameters
  such as `Bump`'s integer reach the caller. Strings are copied by value in both directions and are
  not written back; failed calls do not write anything back.
- `tests/broker_crash` kills the broker with `TerminateProcess`: `before crash: reference c012b6a9
  broker c012b6a9`, `after kill: status -3 in 0 ms`, `restarted: process 29624`, `after restart:
  reference c012b6a9 broker c012b6a9`, `write-back: 41 -> 42 (result 42)`. `tests/broker_display`
  also kills and restarts its broker: `after restart: texture updates frame 0 = 2, frames presented 3`.

Limits of the broker (E-3): widget and display plugins run over IPC; a standalone renderer plugin
over IPC is not offered (the display plugin bundles its renderer); in/out string arguments are not
written back; clip-rect calls are round trips interleaved with buffered commands (the gauge does not
use them); crash detection uses the process handle rather than a shared-memory heartbeat, which is
sufficient on Windows; there is no OS sandbox (job objects, AppContainer, seccomp) - the broker
protects the host from crashes and memory corruption, not from a plugin that is malicious.

**UI tunnel over the broker** (0.3): the broker now serves `host->ui` from its own table
(`src/broker/ui_shim.cpp`, generated from the UI tunnel signature list): every UI call is a
`UI_CALL` / `UI_REPLY` exchange over the broker shared memory (enlarged to 8 MiB for fonts, styles,
polyline and texture blobs; broker protocol version 3) and is executed by the host in
`src/broker_client/ui_dispatch.cpp` on the host's Dear ImGui context. Texture pixels larger than the
1024-byte inline interact buffer follow the interact struct in the shared block, so markdown images
and LaTeX formula bitmaps upload to host textures through the broker as well. Clipboard uses two new INTERACT operations (`GET_CLIPBOARD`, `SET_CLIPBOARD`).
`DistVisualNodeSystem` runs in the broker process end to end: its UI-tunnel calls, font
registration, icon textures, standard nodes, events and data-driven menus work over IPC
(`tests/broker_area` in that repository: hash `1a55981a`, 160562 vertices). `DistImGuiRichMd` renders
markdown, including LaTeX formulas (MicroTeX + FreeType), in the broker as well
(`tests/richmd_broker` in that repository). The bridge covers all 195 UI-tunnel calls of version 4 (added for imgui_rich_md: font
metrics, state storage, tables, tabs, combos, polygons/ellipses, text with an explicit font).
Each call is one synchronous round trip (about 0.5 s per frame in the debug build for the node
editor); batching the draw commands is the next optimisation.

**C++ broker helper** (`include/sdk/distimgui_broker_client.hpp`, header-only, C++17 and C++20):
hosts that talk to a plugin in the broker process without including the plugin's own header can use
`distimgui::broker::Session` (RAII around `distimgui_broker_start`/`stop`/`restart`, display
`begin_frame`/`present`) and `distimgui::broker::Call` instead of assembling `distimgui_arg[]`
arrays by hand:

```cpp
#include "sdk/distimgui_broker_client.hpp"

distimgui::broker::Session session = distimgui::broker::Session::start_widget(broker_exe, plugin_dll, &caps, &reason);
auto call = session.call("acme", "Gauge", "gauge", value, size, color);
if (call.exec() == 0)
{
    int clicked = call.result();
}
int counter = 41;
session.call("acme", "Bump", counter).exec();  // counter == 42 (in/out argument written back)
```

`Call` accepts INT, BOOL, FLOAT and DOUBLE values or non-const lvalue references (in/out, written
back on success), STR strings (up to 127 bytes, copied by value), VEC2/VEC4 from values, arrays or
(C++20) `std::span`, FLOATS (up to 4 values) and a raw `distimgui_arg` escape hatch. The argument
count is limited to `DISTIMGUI_BROKER_MAX_ARGS` (16). `exec()` returns the broker call status and
`status_text()`/`describe_status()` map `0`, `DISTIMGUI_BROKER_STATUS_DEAD`,
`DISTIMGUI_BROKER_STATUS_TIMEOUT` and `DISTIMGUI_CALL_*` to text. The helper is header-only: it is
installed with the rest of `include/` and compiled only when a host includes it (the test target is
built as C++20 and an object target compiles the same header as C++17). `tests/broker_helper` uses it
against the gauge plugin (`Gauge`, `Bump`, error statuses, restart).

## 10. Status and what remains

Done (0.2, stages A+B+C+D): host services table v2 (memory, log, tunnel, capabilities, widget host,
draw list, textures, input), plugin descriptor and JSON manifest, loader support, isolated widget
plugin example, capability negotiation with textures, C++ SDK, tests, foreign compiler check; the
frame mirror, the renderer plugin contract, the record renderer parity test, the isolated GL3
renderer plugin with pixel parity, and the isolated GLFW+GL3 display plugin with the frame protocol.

Done (0.2, stage E): process isolation in section 9 - broker process, widget calls and display
plugins over shared memory, crash detection and restart, in/out write-back (`tests/broker_gauge`,
`tests/broker_display`, `tests/broker_crash`).

Done (0.3 groundwork): host services version 4 - input snapshot, clipboard and mesh drawing - and
version 5 - the UI tunnel (`host->ui`, `distimgui_ui_tunnel`, currently version 4), tested by
`tests/host_services_v5`. They were added for out-of-tree widget plugins (separate repositories):
`DistImGuiColorTextEdit`, `DistVisualNodeSystem` and `DistImGuiRichMd` compile their unmodified
third-party sources against the host's Dear ImGui headers for types only and implement the
`ImGui::` calls they use through the UI tunnel: no Dear ImGui source is compiled into the plugin,
and all drawing, input, popups, menus and layout execute on the host's own Dear ImGui context.
Version 2 appended the calls VisualNodeSystem needs (mouse/window snapshot details, Begin/End,
menus, popups, Image/ImageButton, ColorPicker4, font size stack, full style copy, polylines, draw
channels); version 3 made the widgets value-based and host-buffer owned; version 4 appended the
calls imgui_rich_md needs (font metrics, state storage, tables, tabs, combos, polygons and
ellipses, text with an explicit font). The UI tunnel is also served over the broker process.

Not planned for 0.2: OS sandboxing (job objects / AppContainer / seccomp), a standalone renderer
plugin over IPC, in/out string arguments.
