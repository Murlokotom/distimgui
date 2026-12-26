# 14. Compatibility matrix

## Packing modes and features

| Feature | SINGLE_STATIC | SINGLE_SHARED | SEPARATED_SHARED |
|---|---|---|---|
| Runtime archive/DLL | one `.a` | one DLL + import lib | `imgui_runtime` DLL |
| Fonts built-in | yes | yes (unless `FONT_PLUGIN`) | separate font DLLs |
| `INCLUDE_IMPLOT` / `INCLUDE_IMPLOT3D` | merged | merged | separate DLLs |
| `BACKEND` | embedded | embedded | platform+renderer+display DLLs |
| `BACKEND_PLUGIN=ON` | configure error | supported | supported |
| `FONT_PLUGIN=ON` | configure error | supported | supported |
| `IPLUGIN_SUPPORT=ON` | merged into `.a` + broker exe | merged into DLL + broker exe | static host libs + broker exe |
| Plugin `STATIC` | supported | supported | supported |
| Plugin `SHARED` | not compatible | supported | supported |
| Plugin `IPLUGIN` | supported (with support ON) | supported (with support ON) | supported (with support ON) |
| `EXAMPLE=ON` | supported | supported | supported |
| Broker executable/tests | Windows only | Windows only | Windows only |

## Backends

| Name | Status | Platform | Requirements |
|---|---|---|---|
| `OPENGL3_GLFW` | available | Windows/Linux | GLFW 3, OpenGL |
| `VULKAN_GLFW` | available when found | Windows/Linux | GLFW 3, Vulkan |
| `DX11_WIN32` | available | Windows | Win32, D3D11/DXGI/D3DCompiler |
| `DX12_WIN32` | recognized, not implemented | Windows | ignored with warning |
| `OPENGL3_WIN32` | recognized, not implemented | Windows | ignored with warning |
| `OPENGL2_GLFW` | recognized, not implemented | Windows/Linux | ignored with warning |
| `NULL` | always built | all | not a `BACKEND` value; headless tests only |

## Dear ImGui

Source version must be 1.93.1 or newer (`IMGUI_VERSION_NUM >= 19310`). Pinned versions are listed in
`cmake/vendor_pins.cmake`.
