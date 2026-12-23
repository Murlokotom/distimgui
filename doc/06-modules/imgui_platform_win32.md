# imgui_platform_win32

Status: draft (S6, implemented)

## Responsibility
Native Win32 windowing and input, and the multi-viewport lifecycle for Windows.

## Sources
`modules/imgui_platform_win32/platform_win32.cpp` plus vendored
`backends/imgui_impl_win32.cpp` (+ header).

## Public API
The platform contract: `distimgui_platform_init/new_frame/update_windows/shutdown`, and
`distimgui_platform_handle_message(hwnd, msg, wparam, lparam)` which the host calls from its window
procedure and which returns non-zero when Dear ImGui consumed the message.

## Internal API exposure
None: public API only.

## Dependencies
`imgui_core`, `dwmapi` (the backend uses DWM for viewport transparency), system `user32`/`gdi32`.

## Build
`imgui_platform_win32` target; static in V3, DLL in V4. Option `DISTIMGUI_BUILD_PLATFORM_WIN32`.

## Implementation notes
- `ImGui_ImplWin32_WndProcHandler` is intentionally declared inside an `#if 0` block upstream (to
  keep `<windows.h>` out of the header). The module declares it itself; a host never needs to know.
- Unlike GLFW, the Win32 backend installs no callbacks: the host must forward messages through
  `distimgui_platform_handle_message()`. `distimgui_platform_init(window, install_callbacks)`
  accepts the flag for interface parity and ignores it.

## Tests
Compiled and exercised by `examples/demo_app_dx11` (Win32 + DX11), verified by a framebuffer
capture. Not part of the golden baseline.
