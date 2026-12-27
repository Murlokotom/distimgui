# 02. ABI contract

## Single owner

Dear ImGui keeps its state in one global context (`GImGui`) and allocates through the
library-wide allocator. The core translation units (`imgui.cpp`, `imgui_draw.cpp`,
`imgui_tables.cpp`, `imgui_widgets.cpp`, `misc/cpp/imgui_stdlib.cpp`, `imgui_demo.cpp`) are
compiled into exactly one runtime target per process. Every other library or plugin either:

- links that runtime (`SINGLE_STATIC`, `SINGLE_SHARED`, `SEPARATED_SHARED` peripheral DLLs,
  plugin `STATIC`/`SHARED`), or
- talks to the host through the isolated-plugin C ABI and host services (`IPLUGIN`).

Linking the runtime twice in one process is unsupported and breaks `GImGui`, allocators and fonts.

## ABI hash

Configure computes `DISTIMGUI_ABI_HASH` (SHA-256) over the Dear ImGui headers,
`DISTIMGUI_ABI_VERSION`, the C++ standard, pointer size and profile. It is available at runtime
through `distimgui_abi_hash()`, and in the generated header `dist/distimgui_config.h` as
`DISTIMGUI_ABI_HASH`. The isolated-plugin loader records the host runtime and validates plugins
against the host services and UI tunnel version contract.

## Compatibility rules

- `STATIC` and `SHARED` plugins share the host's Dear ImGui objects: they must be built with the
  same compiler ID/version, CRT and ABI, and `SHARED` requires a shared host runtime
  (`SINGLE_SHARED` or `SEPARATED_SHARED`). The plugin CMake packages validate this at configure time.
- `IPLUGIN` plugins use only the C ABI, host services (v6 extends the v5 table append-only) and UI tunnel v5 (v5 extends v4 append-only); they work with every host
  packing mode when `IPLUGIN_SUPPORT=ON`, and may be built by a different compiler.
- Host services version is 5; UI tunnel version is 4.
