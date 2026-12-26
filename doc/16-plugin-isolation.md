# 16. Plugins: isolated plugins and three-mode widget plugins

## 1. Isolated plugins (IPLUGIN)

An isolated plugin is a DLL loaded through `dist_imgui_loader`. It is compiled without Dear ImGui
source, links no host library, owns its heap and may use a different compiler than the host.

Its contract is the C ABI:

- `distimgui_plugin_export_v1()` export descriptor (module id, version, compiler name, host services
  range, init/shutdown/manifest callbacks, isolation `c-abi`);
- host services version **5** (`include/host/distimgui_host.h`): memory, textures, IO, drawing,
  clipboard, UI tunnel;
- UI tunnel version **4** (`include/host/distimgui_ui_tunnel.h`) for Dear ImGui calls, including
  child windows, tables, tabs, combos, style/font queries and text/input operations;
- a static JSON manifest (`distimgui.plugin/1`) declaring widgets, capabilities and requirements;
- the widget call tunnel: module tables are registered during `PluginInit` and called by name from
  the host (`distimgui_call_*` / `distimgui::client::Call`).

`IPLUGIN_SUPPORT=ON` builds `dist_imgui_loader`, `dist_imgui_host_services`,
`dist_imgui_widget_tunnel`, `dist_imgui_broker_client`, `dist_imgui_abi`, the generated
`imgui_widgets_tunnel` table and `distimgui_broker(.exe)`. In single modes these are part of the
single runtime; in `SEPARATED_SHARED` they are separate static host libraries. With
`IPLUGIN_SUPPORT=OFF` they are absent and an `IPLUGIN` plugin package fails at configure time.

### Broker

`distimgui_broker` (Windows only; named shared memory and events) runs an isolated plugin out of
process over shared memory; host-service and UI-tunnel calls travel through IPC, and a plugin crash
is reported/restarted without taking the host down. The broker client is
`DistImgui::dist_imgui_broker_client` (C) and `include/sdk/distimgui_broker_client.hpp`
(C++17/20 helper). On Linux/other platforms the broker client and executable are not built and the
broker tests are skipped; loader, host services, UI tunnel and widget tunnel remain available.

## 2. Widget plugin repositories: STATIC, SHARED, IPLUGIN

Every plugin repository (`DistImGuiColorTextEdit`, `DistVisualNodeSystem`, `DistImGuiRichMd`)
provides three independent options, all `ON` by default, with distinct library names and CMake
targets:

| Option | Output | Requirements | Public header macro |
|---|---|---|---|
| `STATIC` | `libdistimgui_<name>_static.a` | host compiler ID/version/CRT/ABI; any packing | `DISTIMGUI<NAME>_STATIC` |
| `SHARED` | `libdistimgui_<name>_shared.dll` + import lib | host shared packing (`SINGLE_SHARED` or `SEPARATED_SHARED`), same compiler/CRT/ABI | `DISTIMGUI<NAME>_SHARED` |
| `IPLUGIN` | `libdistimgui_<name>_iplugin.dll` | host `IPLUGIN_SUPPORT=ON`; cross-compiler allowed | `DISTIMGUI<NAME>_IPLUGIN` |

Macro names: `DISTIMGUICOLORTEXTEDIT_*`, `DISTVISUALNODESYSTEM_*`, `DISTIMGUIRICHMD_*`.

All three modes use **one shared public header** per plugin (for example
`distimgui_richmd/richmd.hpp`). At most one mode macro may be defined; if none is defined the header
defaults to `IPLUGIN` (calls become no-ops/default values when the plugin is not loaded). `STATIC`
and `SHARED` require the linked library (a missing library is a link error, not a no-op).

Common header API additions in every mode:

- `Available()`: true in `STATIC`/`SHARED`; `IPLUGIN` checks that the module is registered/loaded;
- `Initialize()`: returns true in `STATIC`/`SHARED`; `IPLUGIN` returns `Available()`;
- `Shutdown()`: no-op in all modes (the library stays loaded).

Frame and current-window semantics are preserved in every mode: `ShowEditor`/`ShowArea`/
`RenderDocument` draw in the host's current window at the current cursor position using the host's
Dear ImGui context. In `STATIC`/`SHARED` the unmodified upstream code calls Dear ImGui directly
through the host runtime; in `IPLUGIN` the same code is compiled against the UI tunnel shim and
executes on the host through host services.

### Plugin CMake validation and packages

Each plugin exports installed targets for every enabled mode:

- `DistImGuiColorTextEdit::plugin_static`, `::plugin_shared`, `::plugin_iplugin`
- `DistVisualNodeSystem::plugin_static`, `::plugin_shared`, `::plugin_iplugin`
- `DistImGuiRichMd::plugin_static`, `::plugin_shared`, `::plugin_iplugin`

The exported targets propagate the corresponding mode compile definition. Configure-time validation
compares `DistImgui_PACKING`, `DistImgui_IPLUGIN_SUPPORT`, `DistImgui_CXX_COMPILER_ID` and
`DistImgui_CXX_COMPILER_VERSION` and fails with a clear message when incompatible.

### Plugin examples and tests

Each enabled mode builds its own example executable from one common source
(`<name>_demo_static`, `<name>_demo_shared`, `<name>_demo_iplugin`) and its own test executable
(`*_smoke_static`, `*_smoke_shared`, `*_smoke_iplugin`). The IPLUGIN DLL is also checked with
`tools/check_isolated.py` (`no_host_imports`: it must not import `imgui` or `dist_imgui` symbols).
A `*_mode_parity` test runs all built modes and compares their functional signatures. Broker tests
run for IPLUGIN only. All plugin tests build and run against an installed distimgui package
(`SINGLE_SHARED` + `OPENGL3_GLFW` + `IPLUGIN_SUPPORT=ON` is the reference configuration).
