# Hard example (`usertest`)

Interactive test of distimgui `SEPARATED_SHARED` + four isolated plugins
(`DistImGuiLua`, `DistImGuiColorTextEdit`, `DistVisualNodeSystem`, `DistImGuiRichMd`) in
`IPLUGIN` mode: all UI of the three widget plugins is created and drawn by the Lua script
`usertest.lua` through `DistImGuiLua`.

## External projects and FetchContent

All external projects are included through `FetchContent`:

- `DistImgui` — `SEPARATED_SHARED=ON`, `BACKEND_PLUGIN=ON`, backends
  `OPENGL3_GLFW;DX11_WIN32`, `IPLUGIN_SUPPORT=ON`;
- `DistImGuiLua` — `IPLUGIN=ON` only (the plugin is loaded through `distimgui::Runner`, the script
  `usertest.lua` is loaded through `DistImGuiLua::LoadFile`);
- `DistImGuiColorTextEdit`, `DistVisualNodeSystem`, `DistImGuiRichMd` — `IPLUGIN=ON` only.

Repositories are fetched from GitHub by default (`*_GIT_REPOSITORY`, `*_GIT_TAG` cache variables).
Installed `DistImgui` and plugin packages are used when found; otherwise the dependencies are
fetched from GitHub. Local checkout paths can be selected explicitly with the standard
`FetchContent` override variables:

```powershell
cmake -S example/hard -B build/hard -G Ninja -DCMAKE_BUILD_TYPE=Debug `
  -DFETCHCONTENT_SOURCE_DIR_DISTIMGUI=E:/Projects/newimgui/distributed_imgui `
  -DFETCHCONTENT_SOURCE_DIR_DISTIMGUILUA=E:/Projects/newimgui/DistImGuiLua `
  -DFETCHCONTENT_SOURCE_DIR_DISTIMGUICOLORTEXTEDIT=E:/Projects/newimgui/DistImGuiColorTextEdit `
  -DFETCHCONTENT_SOURCE_DIR_DISTVISUALNODESYSTEM=E:/Projects/newimgui/DistVisualNodeSystem `
  -DFETCHCONTENT_SOURCE_DIR_DISTIMGUIRICHMD=E:/Projects/newimgui/DistImGuiRichMd
```

The host code in `main.cpp` does not call the three widget plugin APIs directly: it loads
`DistImGuiLua`, enables native modules for the `usertest` script and loads the plugins through
`DistImGuiLua::LoadNativeModule`; each frame it executes `DistImGuiLua::ExecScript("usertest")`.
The Lua script finds modules in `distimgui.modules` by `module_id` (`colortextedit`,
`visualnodesystem`, `richmd`), creates objects (editor, node area, Markdown context), draws windows
through `imgui.*` and calls plugin functions.

## Build, install, run

The default install prefix is `<repo>/exec/<Debug|Release>` (two levels above `example/hard`).
`cmake --install` places the executable, `usertest.lua`, all runtime and plugin DLLs, and the
missing MinGW/GLFW/FreeType system libraries into `exec/<Debug|Release>/bin` (the script
`cmake/DistImguiRuntimeDeps.cmake` scans the installed binaries and copies their dependencies).
After installation the application runs without adding `C:\msys64\ucrt64\bin` to `PATH`.

```powershell
cmake --build build/hard
cmake --install build/hard
.\exec\Debug\bin\usertest.exe
```

Automated hidden check (OpenGL and DX11 switching, font switching, unloading and loading a Lua
module, window resize, screenshots `usertest_smoke_dx11.bmp` and `usertest_smoke_opengl3.bmp`):

```powershell
.\exec\Debug\bin\usertest.exe --smoke
```

The initial backend can also be selected: `--backend DX11_WIN32` or `--backend OPENGL3_GLFW`.

## What is in the window

- **Visual driver** — select the active backend (`OPENGL3_GLFW` / `DX11_WIN32`); switching happens
  at runtime: the window and renderer are recreated while the Dear ImGui context and plugins are
  preserved.
- **Font driver** — select the font rasterizer (`stb_truetype` / `freetype`) at runtime.
- **Plugins via DistImGuiLua** — status of the three plugins loaded through
  `DistImGuiLua::LoadNativeModule`:
  - `Loaded` — load/unload a native module for the script (`LoadNativeModule` /
    `UnloadNativeModule`); on unload the Lua script resets the plugin state, on load it recreates it;
  - `Load all` / `Unload all` buttons.
- **Fullscreen (F11)** — toggle windowed/fullscreen mode; the window position and size are saved
  before entering and restored on exit.
- **Screenshot** — saves a frame to BMP (`usertest_screenshot_N.bmp` next to the exe) through
  `distimgui_display_screenshot`; supported by both backends.
- **Show Dear ImGui demo** — the standard Dear ImGui demo.
- Plugin windows (created and drawn by `usertest.lua`):
  - `ImGuiColorTextEdit plugin (Lua)` — editor with Undo/Redo, Read-only, Line numbers, Word wrap,
    MiniMap, Whitespaces, language selection, palette, Tab 2/4, markers, Squiggles, Copy/Cut/Paste,
    Select all, Focus, ScrollToLine and text reset;
  - `DistImGuiRichMd plugin (Lua)` — Markdown document with a table, code and LaTeX formulas;
    Document/Inline/Raw/Folding modes, Foldable headings, Selectable text, ScrollToHeading;
  - `VisualNodeSystem plugin (Lua)` — graph of two nodes with a connection, Zoom +/-
    CenterViewOnAllElements, UnselectAll, Clear/Rebuild, node styles, JSON serialization and a
    context menu that adds a node.

## Acknowledgements

- [distimgui](https://github.com/Murlokotom/distimgui) — the host runtime, plugin loader and helper
  library this example is built for.
- [DistImGuiLua](https://github.com/Murlokotom/DistImGuiLua) — the Lua plugin used to drive the
  script.
- [DistImGuiColorTextEdit](https://github.com/Murlokotom/DistImGuiColorTextEdit) — the script
  editor widget plugin.
- [DistVisualNodeSystem](https://github.com/Murlokotom/DistVisualNodeSystem) — the node editor
  widget plugin.
- [DistImGuiRichMd](https://github.com/Murlokotom/DistImGuiRichMd) — the rich Markdown widget
  plugin.
- [LuaJIT](https://github.com/LuaJIT/LuaJIT) — the Lua runtime embedded by DistImGuiLua.
- [Dear ImGui](https://github.com/ocornut/imgui) — the UI library used by the host and plugins.
