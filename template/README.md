# distimgui plugin template

A minimal out-of-tree plugin project built against **distimgui** obtained with `FetchContent`.
One small gadget widget is compiled in three independent modes, each with a matching demo app:

| Mode | Option | Target | How the widget draws |
|---|---|---|---|
| `STATIC` | `TEMPLATE_STATIC=ON` | `distimgui_template_static` | static archive linked into the app; direct Dear ImGui calls |
| `SHARED` | `TEMPLATE_SHARED=ON` | `distimgui_template_shared` | shared plugin DLL linked to the host runtime; direct Dear ImGui calls |
| `IPLUGIN` | `TEMPLATE_IPLUGIN=ON` | `distimgui_template_iplugin` | isolated DLL over the C ABI, host services v6 and UI tunnel v5 |

```
include/distimgui_template/gadget.hpp   public API for all modes
src/gadget.cpp                          the widget, direct and isolated implementations, plugin export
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
| `src/gadget.cpp` | widget drawing (direct Dear ImGui or host UI tunnel) and the plugin manifest/export |
| `app/main.cpp` | window title and demo layout |
| `CMakeLists.txt`, `src/CMakeLists.txt`, `app/CMakeLists.txt` | target and project names |

Rules demonstrated by the template:

1. An `IPLUGIN` includes no Dear ImGui header and links no host library; it compiles against the
   public headers only, exports `distimgui_plugin_export_v1`, registers a widget-tunnel table, and
   draws only through `distimgui_ui_tunnel`.
2. `STATIC` and `SHARED` use the same widget implementation with direct Dear ImGui calls and must
   match the host compiler/CRT; `IPLUGIN` links its own CRT statically and can use another compiler.
3. External projects are fetched with `FetchContent`; nothing reaches into a `distimgui` build tree.
