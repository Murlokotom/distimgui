# 0020. Backend/font plugins and three-mode widget plugins

- Status: accepted

## Backends and fonts

- `BACKEND_PLUGIN=ON`: each selected `RENDERER_PLATFORM` pair becomes one combined unisolated DLL
  named `libbackend<renderer>_<platform>` with an export anchor, auto-registration and runtime
  selection through `distimgui_backend_*`. Only allowed in shared packing.
- `FONT_PLUGIN=ON`: both `stb_truetype` and `freetype` are built as unisolated façade DLLs. The
  runtime owns the atlas and the rasterizer registry (`distimgui_fonts_select/apply`); default is
  `stb_truetype`. Only allowed in shared packing.

## Widget plugin repositories

Each plugin builds independent `STATIC`, `SHARED` and `IPLUGIN` outputs with distinct names:

- `STATIC`: archive linked into the executable; uses the host Dear ImGui; any packing; same
  compiler/CRT/ABI required.
- `SHARED`: DLL + import library linked to the host shared runtime; requires shared packing; same
  compiler/CRT/ABI required.
- `IPLUGIN`: isolated DLL over the C ABI/UI tunnel; any packing with `IPLUGIN_SUPPORT=ON`;
  cross-compiler allowed.

One public header per plugin is selected by `DISTIMGUI<NAME>_STATIC/SHARED/IPLUGIN`; no macro means
`IPLUGIN` (no-op when not loaded). `STATIC`/`SHARED` require the library. Each header adds
`Available()`, `Initialize()`, `Shutdown()`. Each plugin installs CMake targets
`<Package>::plugin_static/shared/iplugin` with configure-time validation of packing, support and
compiler/ABI. Examples and tests are built per enabled mode, include no-host-imports checks for
`IPLUGIN` and parity checks across modes.
