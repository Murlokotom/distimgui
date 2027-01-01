# Trusted Dear ImGui `IPLUGIN` example

Standalone host and isolated trusted plugin showing
`DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI` (ADR 0023): the standard Dear ImGui demo window is
drawn by a separate plugin process module that has no import of `imgui` or `distimgui` symbols.

- `demo_plugin.cpp` builds `libdistimgui_demo_iplugin` as a trusted plugin. It compiles the host's
  exact `imgui.h` / `imgui_internal.h` and the pre-generated function-table forwarders and ABI
  probe, binds its private `GImGui` to the host context and calls `ImGui::ShowDemoWindow()` through
  the function table. On Windows the plugin embeds the GCC runtime (libgcc, libstdc++,
  winpthread) statically, so the DLL imports only system DLLs.
- `main.cpp` is the host: `distimgui::Runner` creates the window, selects a backend and loads the
  trusted plugin. The small `trusted_iplugin` status window shows the plugin state, recovery
  status and a backend selector; the plugin draws its own `Trusted demo plugin` window with a
  checkbox to show/hide the Dear ImGui demo and lifecycle counters.

## Build, install, run

The example works in two ways:

- **In-tree**: `distributed_imgui/CMakeLists.txt` adds `example/trusted_iplugin` when `EXAMPLE=ON`
  and `IPLUGIN_SUPPORT=ON`; it links the in-tree targets and generated trusted sources.
- **Standalone**: configure this directory directly; `FetchContent` uses an installed `DistImgui`
  package when found, otherwise downloads `distimgui` (inside a distimgui checkout the enclosing
  source tree is used automatically; override another checkout with
  `-DFETCHCONTENT_SOURCE_DIR_DISTIMGUI=/path/to/distributed_imgui`). The build installs
  `trusted_iplugin` and `libdistimgui_demo_iplugin` into `<repo>/exec/<Debug|Release>/bin` (or
  `lib` on Linux) together with the runtime DLLs and missing MinGW/GLFW/FreeType runtime
  dependencies.

```powershell
cmake -S example/trusted_iplugin -B build/trusted_iplugin -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/trusted_iplugin
cmake --install build/trusted_iplugin
.\exec\Release\bin\trusted_iplugin.exe
```

Automated hidden check (30 frames, loading and drawing the trusted demo plugin):

```powershell
.\exec\Release\bin\trusted_iplugin.exe --smoke
```

The default backend is `DX11_WIN32` on Windows and `OPENGL3_GLFW` on Linux; when built with both
backends it can be switched in the `trusted_iplugin` window or with
`--backend OPENGL3_GLFW|DX11_WIN32`.

## Files

```
CMakeLists.txt   in-tree/standalone build of the trusted plugin and host
main.cpp         host: Runner, plugin loading, status window and backend selector
demo_plugin.cpp  trusted Dear ImGui demo plugin (DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI)
```

## Acknowledgements

- [distimgui](https://github.com/Murlokotom/distimgui) — the host runtime, plugin loader and
  generated trusted-plugin support this example is built for.
- [Dear ImGui](https://github.com/ocornut/imgui) — the UI library and standard demo window drawn by
  the trusted plugin.
