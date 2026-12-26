# 14. Compatibility matrix

## 1. Packing modes and features

| Feature | SINGLE_STATIC | SINGLE_SHARED | SEPARATED_SHARED |
|---|---|---|---|
| Runtime archive/DLL | one `.a` | one DLL + import lib | `imgui_runtime` DLL |
| Fonts built-in | yes | yes (unless `FONT_PLUGIN`) | separate font DLLs |
| `INCLUDE_IMPLOT` / `INCLUDE_IMPLOT3D` | merged | merged | separate DLLs |
| `BACKEND` | embedded | embedded | platform+renderer+display DLLs |
| `BACKEND_PLUGIN=ON` | configure error | supported | supported |
| `FONT_PLUGIN=ON` | configure error | supported | supported |
| `IPLUGIN_SUPPORT=ON` | merged into `.a` + broker exe | merged into DLL + broker exe | static host libs + broker exe |
| `IPLUGIN_SUPPORT=OFF` | removes plugin infra | removes plugin infra | removes plugin infra |
| Plugin `STATIC` | supported | supported | supported |
| Plugin `SHARED` | not compatible | supported | supported |
| Plugin `IPLUGIN` | supported (with support ON) | supported (with support ON) | supported (with support ON) |
| `EXAMPLE=ON` | supported | supported | supported |
| `DISTIMGUI_CXX_STANDARD=11` | supported | configure error | configure error |
| Broker executable/tests | Windows only | Windows only | Windows only |

## 2. Backends

| Name | Status | Platform | Requirements |
|---|---|---|---|
| `OPENGL3_GLFW` | available | Windows/Linux | GLFW 3, OpenGL |
| `VULKAN_GLFW` | available when found | Windows/Linux | GLFW 3, Vulkan |
| `DX11_WIN32` | available | Windows | Win32, D3D11/DXGI/D3DCompiler |
| `DX12_WIN32` | recognized, not implemented | Windows | ignored with warning |
| `OPENGL3_WIN32` | recognized, not implemented | Windows | ignored with warning |
| `OPENGL2_GLFW` | recognized, not implemented | Windows/Linux | ignored with warning |
| `NULL` | always built | all | not a `BACKEND` value; headless tests only |

## 3. Plugin modes

| Mode | Header macro | Library | Compiler/CRT/ABI | Host packing |
|---|---|---|---|---|
| Static | `DISTIMGUI<NAME>_STATIC` | `libdistimgui_<name>_static.a` | same as host | any |
| Shared | `DISTIMGUI<NAME>_SHARED` | `libdistimgui_<name>_shared.dll` + import lib | same as host | `SINGLE_SHARED`/`SEPARATED_SHARED` |
| Isolated | `DISTIMGUI<NAME>_IPLUGIN` (default if no macro) | `libdistimgui_<name>_iplugin.dll` | independent | any with `IPLUGIN_SUPPORT=ON` |

## 4. Dear ImGui

Source version must be 1.93.1 or newer (`IMGUI_VERSION_NUM >= 19310`). Pinned versions are listed in
`cmake/vendor_pins.cmake`.

## 5. Linux notes

- Verified with Ubuntu 26.04 (GCC 15.2, Clang) for `SINGLE_SHARED`, `SINGLE_STATIC`,
  `SEPARATED_SHARED`, `FONT_PLUGIN`, `BACKEND_PLUGIN`, no-plots, no-IPLUGIN, and all three plugin
  repositories.
- The broker is Windows only (named shared memory/events); on Linux it is omitted and broker tests
  are skipped.
- Required packages: `build-essential cmake ninja-build libglfw3-dev libgl1-mesa-dev
  libfreetype-dev libclang-dev python3-clang libx11-dev python3` (plus `xvfb` for `example_smoke`).
