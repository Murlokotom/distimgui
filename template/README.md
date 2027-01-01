# distimgui plugin template

A minimal out-of-tree plugin project built against **distimgui** obtained with `FetchContent`.
One small gadget widget is compiled in three independent modes, each with a matching demo app:

| Mode | Option | Target | How the widget draws |
|---|---|---|---|
| `STATIC` | `TEMPLATE_STATIC=ON` | `distimgui_template_static` | static archive linked into the app; direct Dear ImGui calls |
| `SHARED` | `TEMPLATE_SHARED=ON` | `distimgui_template_shared` | shared plugin DLL linked to the host runtime; direct Dear ImGui calls |
| `IPLUGIN` | `TEMPLATE_IPLUGIN=ON` | `distimgui_template_iplugin` | isolated DLL over the C ABI, host services 5..7 and UI tunnel v6; the same normal `ImGui::` calls are routed through `imgui_tunnel_shim.cpp` |

```
include/distimgui_template/gadget.hpp   public API for all modes
src/gadget.cpp                          the widget: ordinary ImGui:: calls plus plugin export/manifest
src/imgui_tunnel_shim.cpp/.h            IPLUGIN-only ImGui:: -> host UI tunnel bridge
app/main.cpp                            demo app, built once per mode
```

## Build and install

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
cmake --install build
```

`FetchContent` downloads and builds `distimgui` from
`https://github.com/Murlokotom/distimgui.git` (`DISTIMGUI_GIT_REPOSITORY` / `DISTIMGUI_GIT_TAG`).
When the template is configured inside a `distimgui` checkout, the enclosing source tree is used
automatically as the FetchContent source. For another local checkout, use the standard override:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DFETCHCONTENT_SOURCE_DIR_DISTIMGUI=/path/to/distributed_imgui
```

The default install prefix is `<repo>/exec/<Debug|Release>` (the parent directory of this
`template/` folder). After `cmake --install`, `exec/<Debug|Release>/bin` contains:

- `template_app_static.exe`, `template_app_shared.exe`, `template_app_iplugin.exe`;
- `libdistimgui_template_shared.dll` and `libdistimgui_template_iplugin.dll`;
- `libdistimgui.dll` and the plugin's public header/library files;
- the MinGW C/C++ runtime, GLFW, FreeType and their transitive DLLs, copied by the install script.

The installed binaries run without changing `PATH`. Each app accepts `--smoke` for an 8-frame
hidden run; the isolated app also accepts `--plugin <path>` to load another build of the plugin.

## What to change

| File | Change |
|---|---|
| `include/distimgui_template/gadget.hpp` | public widget API and mode selection |
| `src/gadget.cpp` | widget drawing with ordinary `ImGui::` calls and the plugin manifest/export |
| `src/imgui_tunnel_shim.cpp/.h` | `IPLUGIN`-only implementation of the used `ImGui::` functions over `distimgui_ui_tunnel` |
| `app/main.cpp` | window title and demo layout |
| `CMakeLists.txt`, `src/CMakeLists.txt`, `app/CMakeLists.txt` | target and project names |

Rules demonstrated by the template:

1. `src/gadget.cpp` is identical in all modes: it calls normal `ImGui::TextUnformatted`, `Button`,
   `SameLine`, `SliderFloat`, `ProgressBar`, `PushID`/`PopID` and compiles against the public Dear
   ImGui headers. `STATIC` and `SHARED` resolve those calls to the host runtime.
2. In `IPLUGIN`, the plugin links no host library and compiles no Dear ImGui sources. Its own
   `src/imgui_tunnel_shim.cpp` defines the subset of `ImGui::` functions the widget calls and
   forwards each one to the host's UI tunnel (current version 6); `imgui_tunnel_shim.h` gives the shim the active
   host services pointer. Adding a new `ImGui::` call to `gadget.cpp` means adding its one-line
   forwarding function to the shim (and to the UI tunnel if not already covered).
3. The `IPLUGIN` target links `DistImgui::imgui_config`, so the generated Dear ImGui compile-time
   configuration (including 32-bit `ImDrawIdx` by default) matches the host. `IPLUGIN` links its own
   CRT statically and can use another compiler; `STATIC`/`SHARED` must match the host compiler/CRT.
4. External projects are fetched with `FetchContent`; nothing reaches into a `distimgui` build tree.

## Acknowledgements

- [distimgui](https://github.com/Murlokotom/distimgui) — the host runtime, plugin modes and
  helper library this template targets.
- [Dear ImGui](https://github.com/ocornut/imgui) — the UI library used by the template widget.
