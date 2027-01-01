# Simple example

The reference demo application: public runtime API only, backend selection through the registry,
Dear ImGui / ImPlot / ImPlot3D demo windows and the runtime backend/font switching UI.

The project works in two ways:

- **In-tree**: `distributed_imgui/CMakeLists.txt` adds `example/simple` when `EXAMPLE=ON` and links
  its in-tree targets.
- **Standalone**: configure this directory directly; `FetchContent` downloads `distimgui` (inside a
  distimgui checkout the enclosing source tree is used automatically; override another checkout
  with `-DFETCHCONTENT_SOURCE_DIR_DISTIMGUI=/path/to/distributed_imgui`) and the demo is installed
  into `<repo>/exec/<Debug|Release>/bin` together with the runtime DLLs and the missing
  MinGW/GLFW/FreeType runtime dependencies.

```bash
cmake -S example/simple -B build/simple -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/simple
cmake --install build/simple
DISTIMGUI_DEMO_SMOKE=1 exec/Debug/bin/distimgui_demo.exe
```

`distimgui_demo` accepts `DISTIMGUI_DEMO_SMOKE=1` for a hidden 8-frame smoke run. It lists every
registered backend in its window; any implemented backend can be used by configuring distimgui with
`-DBACKEND=<RENDERER>_<PLATFORM>` (and `-DBACKEND_PLUGIN=ON` for runtime switching).

## Acknowledgements

- [distimgui](https://github.com/Murlokotom/distimgui) — the runtime, examples and plugin
  infrastructure this demo is part of.
- [Dear ImGui](https://github.com/ocornut/imgui) — the UI library and demo windows.
- [ImPlot](https://github.com/epezent/implot) and [ImPlot3D](https://github.com/brenocq/implot3d) —
  the optional plotting libraries shown in the demo.
- [GLFW](https://github.com/glfw/glfw), [FreeType](https://github.com/freetype/freetype) and
  [stb](https://github.com/nothings/stb) — platform, font and image support.
