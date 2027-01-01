# 16. Plugins: isolated plugins, three-mode widget plugins and plugin APIs

This document describes how plugins are organised on both sides:

- how an isolated plugin accesses the host's Dear ImGui context and functions;
- how the host discovers, loads and calls plugin functions without including the plugin's header;
- how the three plugin build modes (`STATIC`, `SHARED`, `IPLUGIN`) work;
- how backend/font plugins and the broker fit into the same model.

## 1. Architecture at a glance

```mermaid
flowchart LR
    subgraph Host[Host application]
        HC[Dear ImGui context<br/>runtime: imgui_core/widgets/demo]
        HS[host services v7<br/>memory, textures, IO, draw, module host, ImGui context/table]
        UT[UI tunnel v6<br/>ImGui operations on host context]
        WT[widget tunnel<br/>name -> adapter table]
        LD[dist_imgui_loader]
        APP[application / distimgui::Runner]
        APP --> LD
        APP --> HC
        HC --- HS
        HS --- UT
        WT --- LD
        APP --> WT
    end

    subgraph Plugin[Isolated plugin DLL (IPLUGIN)]
        PS[plugin logic<br/>upstream widget code]
        SHIM[imgui_tunnel_shim.cpp<br/>fake ImGui API -> UI tunnel]
        STATE[plugin state<br/>handles, own heap/CRT]
        MAN[distimgui_plugin_export_v1<br/>init/shutdown/manifest]
        PS --> SHIM
        PS --> STATE
        MAN --> PS
    end

    LD -->|dlopen/LoadLibrary| MAN
    MAN -->|PluginInit(host services)| HS
    SHIM -->|tunnel_ops / draw_text / get_frame_state| UT
    WT -->|dispatch(module, function)| Plugin
```

An isolated plugin DLL:

- links **no** `imgui` or `dist_imgui` library (checked by `no_host_imports` tests);
- compiles upstream code against the host's Dear ImGui **headers** for types, enums and inline
  helpers only; no Dear ImGui `.cpp` is compiled into the plugin;
- receives one pointer to the host services table during `PluginInit`;
- talks to the host's real Dear ImGui context through the UI tunnel (version 6; v4/v5 subsets remain compatible) inside host
  services v7 (v5/v6 plugin ranges remain compatible);
- the separate **trusted** `IPLUGIN` class (ADR 0023) compiles the host's exact `imgui.h` /
  `imgui_internal.h` copies and calls every `IMGUI_API` function through a generated function
  table; it is still isolated from host symbols, binds its own `GImGui` to the one host context,
  passes a layout/imconfig/compiler-family ABI probe on load and supports lifecycle hooks and
  context recovery;
- registers a table of widget functions (widget tunnel) that the host can call by name;
- owns its heap and C++ runtime, linked statically into the DLL on Windows (`-static` /
  `-static-libgcc -static-libstdc++`; no `libstdc++-6.dll`, `libgcc_s_seh-1.dll` or
  `libwinpthread-1.dll` imports), and may use another compiler than the host.

## 2. How an isolated plugin accesses the host ImGui context and functions

### 2.1 Host services and UI tunnel

`include/host/distimgui_host.h` defines `distimgui_host_services` (version 7). Important parts:

- `user` — opaque host pointer passed back to every callback;
- `version`, `struct_size` — checked by `PluginInit`;
- `ui` — pointer to `distimgui_ui_tunnel` (current version 6) with functions such as `get_frame_state`,
  `begin_child`, `end_child`, `draw_rect_filled`, `draw_text`, `calc_text_size`,
  `push_font_id`, `pop_font`, `get_style`, `get_font_baked_ascent`, `text_unformatted`,
  `text_wrapped`, `same_line`, `new_line`, `bullet`, `separator`, `dummy`, `indent`, `unindent`,
  `table_*`, `combo_*`, `button`, `invisible_button`, `text_link`, `image`, ...;
- `texture_create`, `texture_update`, `texture_destroy`, `draw_image` — texture pipeline;
- `io_get_clipboard`, `io_set_clipboard`, `get_time`, `get_cursor_screen_pos`, `invisible_button`,
  `calc_text_size`, ... — host-service shortcuts used by plugins.

- `plugin_open`, `plugin_close`, `plugin_module_id`, `plugin_manifest`, `plugin_call`,
  `plugin_describe` — module host (version 6);
- `imgui_context`, `imgui_function_table`, `imgui_abi`, `imgui_bind_context` — trusted Dear ImGui
  plugin binding (version 7). `imgui_context` is the one host `ImGuiContext*`;
  `imgui_function_table` points to the generated table of all 1200 non-variadic `IMGUI_API`
  functions/methods/constructors/destructors; `imgui_abi` is the host layout probe;
  `imgui_bind_context` rejects any context other than the host's current one.

Texture format details: all drivers accept the same `DISTIMGUI_TEXTURE_*` formats (RGBA8/RGBA32,
Alpha8, BGRA8, RGB8, BGR8, GRAY8, RGBA32F, RGB32F, GRAY32F, RGBA16, GRAY16) through the same
`texture_create`/`texture_update`/`destroy`/`draw_image` calls. The host converts to RGBA32 and
feeds Dear ImGui's `ImTextureData` pipeline; Vulkan performs the upload deferred inside
`ImGui_ImplVulkan_RenderDrawData`, not through a direct queue submission. `distimgui_texture_convert()`
exposes CPU conversion separately (ADR 0024).

The host implements these callbacks in `src/host_services/ui_tunnel.cpp` and
`src/host_services/host_services.cpp` using the real Dear ImGui context of the host frame.

### 2.2 Plugin-side shim (`imgui_tunnel_shim.cpp`)

Upstream widget code calls
`ImGui::...` functions and read a few fields of `ImGuiContext`, `ImGuiWindow`, `ImGuiIO`,
`ImGuiStyle`. In `IPLUGIN` mode the plugin provides these symbols itself in
`src/imgui_tunnel_shim.cpp`:

- a fake `ImGuiContext` / `ImGuiWindow` / `ImFontAtlas` / `ImFontBaked` storage (raw aligned
  storage, no Dear ImGui constructors), plus a fake `GImGui` pointer hidden inside the DLL;
- at `ImGuiTunnel_BeginFrame()` it snapshots the host frame state through
  `get_frame_state`: `ImGuiIO` fields, style, fonts, current window rect/scroll/work rect,
  clip rect, mouse/keyboard state, input text queue, viewport and hovered window;
- each `ImGui::` call in the shim forwards to the corresponding UI-tunnel callback, which executes
  on the host's real context and current window;
- fake `ImFont` handles map to host font IDs registered with `font_add_from_memory`; `PushFont`
  pushes the host font with the requested size;
- draw list methods (`ImDrawList::AddLine`, `AddText`, `AddRectFilled`, `AddImage`, ...) forward to
  host `draw_*` callbacks; `ImDrawList::VtxBuffer.Size` is emulated where upstream code reads it;
- a few layout fields read by upstream code must stay in sync with the host: `ImGuiWindow::DC.IsSameLine`
  is tracked on `SameLine`/`Bullet`/`NewLine`/item calls so upstream line/block state behaves
  exactly like direct Dear ImGui (without this, list items and heading separators can merge);
- at `ImGuiTunnel_EndFrame()` it copies `WantCaptureMouse` back to the host.

```mermaid
sequenceDiagram
    participant App as Host frame
    participant Plugin as Plugin DLL
    participant Shim as imgui_tunnel_shim
    participant HostUI as Host UI tunnel

    App->>Plugin: distimgui::client::Call("mywidget","Draw")
    Plugin->>Shim: ImGuiTunnel_BeginFrame()
    Shim->>HostUI: get_frame_state()
    HostUI-->>Shim: window, style, fonts, input, mouse
    Plugin->>Shim: ImGui::Text / SameLine / Bullet / AddLine
    Shim->>HostUI: text_unformatted / same_line / bullet / draw_line
    HostUI->>App: real Dear ImGui calls on host context
    Plugin->>Shim: ImGuiTunnel_EndFrame()
    Shim->>HostUI: set_want_capture_mouse()
    HostUI-->>App: return call result
```

### 2.3 Trusted Dear ImGui plugin class (ADR 0023)

A plugin that needs real Dear ImGui headers (ImPlot, ImPlot3D, ImAnim, `imgui_internal.h` users)
uses `isolation = DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI` and
`flags = DISTIMGUI_PLUGIN_FLAG_TRUSTED`:

- the plugin still imports no host/ImGui symbols; it compiles exact copies of
  `include/third_party/imgui/imgui.h` and `imgui_internal.h`, plus the generated sources from
  `share/distimgui/trusted/`:
  `distimgui_imgui_plugin_forwarders.cpp` (definitions of every `IMGUI_API` function, global
  helper, method, constructor/destructor; variadic wrappers call their `*V` companion) and
  `distimgui_imgui_abi_probe.cpp`;
- `init()` calls `distimgui_trusted_imgui_bind(host, &reason)` from
  `include/host/distimgui_trusted_imgui.hpp`. It validates host services v7, installs the host
  function table, checks `host->imgui_bind_context` (rejecting foreign contexts), sets the
  plugin's private global `GImGui` to the host context and verifies `ImGui::GetCurrentContext()`.
  All calls use real C++ signatures through the table; there is no argument serialization;
- the loader calls the plugin's `imgui_abi()` probe on open and compares Dear ImGui version,
  pointer size, structure sizes, field offsets, layout hash, imconfig hash and compiler family
  with the host probe. GCC and Clang are interoperable (Itanium ABI); MSVC/unknown are rejected;
- lifecycle hooks in the export descriptor: `after_load` (after successful `init`),
  `before_unload` (before `shutdown`), `begin_frame` and `end_frame` around the existing `frame`,
  and `recover(state, host, new_context, &reason)` after host context recreation. All descriptor
  additions are append-only and covered by `struct_size`; old C-ABI v1 descriptors still load.
  Existing `frame` remains unchanged;
- every callback is wrapped at the boundary. On an exception the plugin is marked
  `disabled_after_error`; `Runner` unloads it, recreates the display/ImGui context, calls
  `recover()` on remaining plugins to keep their state and rebind `GImGui`, calls
  `RunnerParams::plugin_recovery`, and exposes/draws the mandatory
  `"plugin disabled after error: <module>: <reason>"` status.

`tools/gen_trusted_imgui.py` regenerates the table/probe; the host services table is version 7 and
`distimgui_plugin_info` appends `trusted`, `disabled_after_error` and `status_text`.
`example/trusted_iplugin/` is a complete trusted plugin example: it builds the trusted demo plugin
and a `Runner` host, loads the plugin, and draws the standard Dear ImGui demo through the generated
function table.

### 2.4 Plugin lifecycle exports

Each isolated plugin exports `distimgui_plugin_export_v1()` returning a static
`distimgui_plugin_export` (`include/host/distimgui_plugin.h`):

- `isolation = DISTIMGUI_PLUGIN_ISOLATION_C_ABI` or `..._TRUSTED_IMGUI` (trusted flag);
- `services_min` / `services_max` declare the accepted host-services range (v5/v6 plugins remain accepted by the v7 loader);
- `module_id`, `display_name`, `module_version`, `compiler`;
- `init(host, &state, &reason)`, `shutdown(state)`, `frame(state)`, `manifest()`;
- appended optional fields: `flags`, `imgui_abi`, `after_load`, `before_unload`, `begin_frame`,
  `end_frame`, `recover`.

`PluginInit` validates the host services version/size/UI tunnel version, sets the shim host,
creates plugin state, installs texture callbacks if needed, and registers the widget table with
`host->tunnel_register(host->user, module_name, entries, count)`.

## 3. How the host accesses plugin functions

### 3.1 Loading and lifetime

```cpp
distimgui_plugin_handle* plugin = distimgui_loader_plugin_open("libdistimgui_mywidget_iplugin.dll");
if (!plugin) { /* distimgui_loader_error() */ }

const char* reason = nullptr;
if (distimgui_loader_plugin_init(plugin, distimgui_host_services_instance(), &reason) != DISTIMGUI_PLUGIN_OK) {
    /* reason: version/services/format refusal */
}
const distimgui_plugin_info* info = distimgui_loader_plugin_info(plugin);       // identity/compiler/state
const char* manifest = distimgui_loader_plugin_manifest(plugin);               // JSON manifest
distimgui_loader_plugin_shutdown(plugin);                                      // unregisters tunnel module
distimgui_loader_plugin_close(plugin);
```

The loader is `include/loader/distimgui_loader.h` (`dist_imgui_loader`). It checks the export
descriptor and ABI/services contract. On shutdown the loader unregisters the plugin's tunnel
module (`distimgui_tunnel_unregister_module(info->module_id)`), so unloading a DLL never leaves
stale function pointers or module-name pointers in the widget-tunnel registry.

### 3.2 Widget tunnel without the plugin header

The host does not need to compile against the plugin's public header. The widget tunnel is
name-addressed and has a header-only C++ helper class:

- `include/sdk/distimgui_client.hpp` — `distimgui::client::Call`;
- `include/tunnel/distimgui_tunnel.h` — C API (`distimgui_call_*`, `distimgui_call_describe`);
- `include/sdk/distimgui_manifest.hpp` — JSON manifest parser (`distimgui::manifest::Document`)
  for discovering module/function names, slot kinds, arities and capabilities at runtime.

```cpp
#include "sdk/distimgui_client.hpp"
#include "sdk/distimgui_manifest.hpp"

// Optional discovery: list functions and signatures from the plugin manifest
distimgui::manifest::Document doc;
std::string parse_error;
if (distimgui::manifest::parse(distimgui_loader_plugin_manifest(plugin), doc, &parse_error)) {
    for (const auto& widget : doc.widgets) {
        // widget.module, widget.name, widget.slots, widget.min_args, widget.max_args, widget.returns
    }
}

// Call a function by (module, function) with positional typed slots
distimgui::client::Call call("mywidget", "Draw");
call.i(&handle).str("##widget").f(&value);
int result = 0;
if (call.exec(&result) != DISTIMGUI_CALL_OK) {
    std::fprintf(stderr, "call failed: %s\n", call.error());
}

// Another example: the gauge plugin's acme/Gauge
distimgui::client::Call gauge("acme", "Gauge");
gauge.str("gauge").f(&value).v2(size_xy).v4(color_rgba);
int clicked = 0;
gauge.exec(&clicked);
```

Slot kinds: `INT`, `FLOAT`, `DOUBLE`, `BOOL`, `STR`, `BUF` (buffer + capacity), `VEC2`, `VEC4`,
`FLOATS`, `DOUBLES`, `INTS`, `PTR`. Every slot is a pointer; output parameters are written back
into the caller's variables. `Call::describe(module, function, &signature)` returns arity and slot
kinds without calling the function. Errors are returned as `DISTIMGUI_CALL_*` codes
(`NO_BACKEND`, `UNKNOWN_FUNCTION`, `TOO_FEW_ARGS`, `TOO_MANY_ARGS`, `KIND_MISMATCH`), never as
crashes.

`distimgui::client::Call` is the recommended helper for calling plugin functions when the plugin
header is not available or when the host wants to be independent of a specific plugin. When the
plugin header *is* available, the plugin's own free functions are thin wrappers around the same
tunnel call.

### 3.3 Broker (Windows)

`distimgui_broker` (built on Windows when `IPLUGIN_SUPPORT=ON`) runs an isolated plugin in a
separate process over named shared memory and events. Host-service/UI-tunnel calls are forwarded
over IPC; a plugin crash is reported and can be restarted without taking the host down. The client
is `DistImgui::dist_imgui_broker_client` and `include/sdk/distimgui_broker_client.hpp`. On Linux
the broker executable/client are omitted and broker tests are skipped; loader, host services, UI
tunnel and widget tunnel remain available.

### 3.4 Host services v6 and v7: nested module host and trusted ImGui plugins

Host services version 6 appends a module-host interface to the host services table (older v5
plugins remain compatible; the loader accepts plugins whose declared range includes v5):

- `plugin_open(user, path, &reason)` opens an isolated plugin, checks its ABI/services contract,
  runs its `init()` with the host services table and returns an opaque handle;
- `plugin_close(user, plugin)` shuts down and closes a plugin loaded that way;
- `plugin_module_id` / `plugin_manifest` expose the plugin identity and manifest;
- `plugin_call(user, plugin, module, function, args, count, result)` and `plugin_describe(...)`
  call/describe functions registered by the plugin in the host widget-tunnel registry.

This lets an isolated plugin (for example a scripting module) load other C-ABI plugins and call
functions by name without the plugin header. A host without IPLUGIN support leaves the new pointers
null; the broker process currently leaves them null as well.

### 3.5 UI tunnel v5 and v6

UI tunnel version 5 appends the remaining basic Dear ImGui operations needed for parity between
direct and isolated modes: sliders, array inputs, progress/radio buttons, menu bars, tree nodes,
table setup/column helpers, list boxes, style/layout helpers, item queries and plots.

UI tunnel version 6 appends the operations needed by ImGuiFileDialog: active-id and key-release
queries, pointer IDs, `SetWindowPos`, window size constraints and window classes, `SeparatorEx`,
`CalcItemSize`, explicit-ID tables, table sort specs (with a dirty-flag setter), hovered table
row/column queries, `SplitterBehavior`, font registration with explicit Unicode glyph ranges, and
additional frame-state fields (cursor screen/local positions, content-region rect, last active id,
nav id, modifier keys and viewport decoration flag). `get_frame_state` writes only the prefix
covered by the caller's `struct_size`, so v5 plugins remain binary-compatible. Existing v4/v5
widget plugins keep working because the table is append-only and plugin code checks the tunnel
version.

## 4. Widget plugin repositories: STATIC, SHARED, IPLUGIN

Widget plugin projects build the same upstream code in three independent modes:

| Mode | Option | Output | How the plugin calls Dear ImGui | Requirements |
|---|---|---|---|---|
| Static | `STATIC` | `libdistimgui_<name>_static.a` | directly, through the host static/shared runtime | same compiler ID/version/CRT/ABI; any host packing |
| Shared | `SHARED` | `libdistimgui_<name>_shared.dll` + import lib | directly, through the host shared runtime | same compiler/CRT/ABI; host `SINGLE_SHARED` or `SEPARATED_SHARED` |
| Isolated C-ABI | `IPLUGIN` | `libdistimgui_<name>_iplugin.dll` | C ABI + host services v7 + UI tunnel v6 | host `IPLUGIN_SUPPORT=ON`; cross-compiler allowed |
| Trusted ImGui | `IPLUGIN` (trusted) | `libdistimgui_<name>_iplugin.dll` | real ImGui headers + generated function table + ABI probe | host `IPLUGIN_SUPPORT=ON`; same ImGui headers/imconfig and GCC/Clang family |

```mermaid
flowchart TB
    subgraph Header[One public header per plugin]
        M{Mode macro}
        M -->|DISTIMGUI_NAME_STATIC| S[static C++ API -> linked plugin/upstream archive]
        M -->|DISTIMGUI_NAME_SHARED| H[direct C++ API -> plugin DLL import lib]
        M -->|DISTIMGUI_NAME_IPLUGIN or none| I[tunnel client -> distimgui::client::Call]
    end
    S --> R[Host Dear ImGui runtime]
    H --> R
    I --> WT[Host widget tunnel -> plugin module]
```

### 4.1 One shared header, mode macros and lifecycle

Each plugin has one public header (for example `distimgui_<name>/<name>.hpp`). At most one mode
macro may be defined; if none is defined the header defaults to `IPLUGIN`:

- `DISTIMGUI<NAME>_STATIC` / `_SHARED` / `_IPLUGIN` (one set per plugin).

`STATIC`/`SHARED` headers call the linked plugin library and its upstream library directly, so the
library is mandatory: a missing library is a link error, not a no-op. In `STATIC`/`SHARED` the
original upstream headers and classes are also installed and usable directly. `IPLUGIN` headers
call the widget tunnel; calls return defaults/no-ops when the plugin is not loaded.

All modes provide:

- `Available()` — true in STATIC/SHARED; in IPLUGIN checks whether the module is registered;
- `Initialize()` — in STATIC/SHARED registers the plugin's tunnel table idempotently for
  Lua/IPLUGIN-style dispatch and returns true; in IPLUGIN returns `Available()`;
- `Shutdown()` — no-op in all modes (the library stays loaded).

Frame and current-window semantics are identical in all modes: plugin draw calls render in the
host's current window at the current cursor position.

### 4.2 CMake validation, packages and installation

Plugin CMake validates the host package at configure time:

- `STATIC`/`SHARED`: `DistImgui_CXX_COMPILER_ID` and `DistImgui_CXX_COMPILER_VERSION` must match;
- `SHARED`: `DistImgui_PACKING` must be `SINGLE_SHARED` or `SEPARATED_SHARED`;
- `IPLUGIN`: `DistImgui_IPLUGIN_SUPPORT` must be `ON`.

Installed targets:

- `<Package>::plugin_static`, `<Package>::plugin_shared`, `<Package>::plugin_iplugin`.

Each target propagates the mode compile definition, `DistImgui::imgui_config` (the generated Dear
ImGui helper imconfig, including 32-bit `ImDrawIdx` by default) and its dependencies
(`DistImgui::runtime` where applicable and any upstream libraries the plugin needs). `IPLUGIN`
targets link `DistImgui::imgui_config` too because they include Dear ImGui headers for types, enums
and draw structures. The plugin package config uses `find_dependency(DistImgui CONFIG)`.

Layout-affecting imconfig variants (`ImDrawIdx`, `IMGUI_USE_WCHAR32`) must match the host; rebuild
plugins against the same installed Distimgui package when changing them
(`doc/10-build-variants-guide.md`). A minimal `IPLUGIN` plugin can use ordinary `ImGui::` calls in
its widget code and provide a small `imgui_tunnel_shim.cpp` implementing the functions it uses over
the host UI tunnel, as shown by `template/`.

Plugin projects can also be included in-tree with `add_subdirectory`; when `DistImgui::runtime`
already exists, their CMake skips `find_package(DistImgui)` and uses the in-tree targets and
variables.

### 4.3 Examples and tests

Each enabled mode builds its own demo (`<name>_demo_static`, `_shared`, `_iplugin`) from one common
source and its own tests (`*_smoke_static`, `_shared`, `_iplugin`). `*_no_host_imports` verifies the
IPLUGIN DLL imports no `imgui`/`dist_imgui` symbols. `*_mode_parity` runs every built mode and
compares a functional signature; layout-sensitive plugins can additionally compare an exact
geometry hash so their tunnel shim matches direct Dear ImGui layout.

## 5. Backend and font plugins

- **`BACKEND_PLUGIN=ON`** (shared packing only): each selected backend pair becomes one unisolated
  DLL `libbackend<renderer>_<platform>` with an anchor export. Consumers link the DLL target; an
  interface `-u`/`--undefined` + `--no-as-needed` option forces the loader to load it and run its
  static registrar. `distimgui_backend_count/name/current/select` switch at runtime.
- **`FONT_PLUGIN=ON`** (shared packing only): both `stb_truetype` and `freetype` are built as
  unisolated façade DLLs. The font atlas stays in core; the runtime owns the rasterizer registry
  (`distimgui_fonts_register/select/apply`). Default is `stb_truetype`; `Runner::RequestFontDriver`
  or `distimgui_fonts_select` switches at runtime.

See `doc/17-runner-and-display.md` for the C++ `Runner` helper that manages the window, backend and
font switching, plugin load/unload and screenshots.
