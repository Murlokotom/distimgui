# 17. Runner helper, display helpers and screenshots

## 1. Overview

`distimgui` exposes three layers:

1. **Raw C display API** (`include/dist/distimgui_display.h`, `dist/distimgui_backend.h`):
   create a window, pump frames, present, switch backend, capture screenshots.
2. **C++ SDK helpers** (`include/sdk/`): `distimgui::Runner` for a complete application loop,
   `distimgui::client::Call` for calling plugin functions without a plugin header, and
   `distimgui::manifest::Document` for plugin discovery.
3. **ImGui internals** compiled once into the runtime (`SINGLE_*` / `imgui_runtime`).

`Runner` is a small header-only C++11 class. It owns the ImGui context, font rasterizer
selection, display/window, visual backend selection, isolated plugins and screenshot requests.

```mermaid
flowchart TD
    A[RunnerParams] --> B[Runner::Initialize]
    B --> C[ImGui::CreateContext]
    C --> D[Font driver: stb_truetype / freetype]
    D --> E[Host services caps from renderer registry]
    E --> F[Visual backend: OPENGL3_GLFW / DX11_WIN32]
    F --> G[distimgui_display_create]
    G --> H[Runner::Run / manual frames]
    H --> I[BeginFrame: display_new_frame + ImGui::NewFrame]
    H --> J[show_gui callback: host UI + plugin calls]
    H --> K[EndFrame: ImGui::Render + present + host_services_poll]
    K --> L[Apply queued backend/font switches]
    L --> H
```

## 2. Display C API helpers

`include/dist/distimgui_display.h`:

| Function | Purpose |
|---|---|
| `distimgui_display_create(const distimgui_display_desc*, distimgui_display**)` | Creates the window, platform context and renderer through the selected backend |
| `distimgui_display_new_frame(display)` | Pumps events, updates platform/renderer frame state and `ImGuiIO::DisplaySize`; returns non-zero when the window should close |
| `distimgui_display_present(display)` | Renders the prepared `ImDrawData` and presents it |
| `distimgui_display_run(display, frame, user)` | Convenience loop: `NewFrame` + callback + `Render` + `present` until close |
| `distimgui_display_size(display, &w, &h)` | Framebuffer/client size |
| `distimgui_display_destroy(display)` | Shuts down renderer, platform and window |
| `distimgui_display_set_fullscreen(display, fullscreen)` | Switches between windowed and fullscreen; remembers windowed position/size and restores them when leaving fullscreen |
| `distimgui_display_is_fullscreen(display)` | Returns 1 when fullscreen |
| `distimgui_display_screenshot(display, path)` | Requests a capture of the next presented frame; optionally writes a 24-bit BMP to `path` (pass `NULL` to only keep the RGBA buffer) |
| `distimgui_display_screenshot_rgba(display, rgba, capacity, &w, &h)` | Copies the last captured RGBA8 image (top-left origin); with `rgba == NULL` or `capacity == 0` only returns dimensions |

Screenshots are taken at the end of `distimgui_display_present`, after the renderer has drawn the
frame and before the swap chain is presented, so the image matches the presented frame:

- **OpenGL (`OPENGL3_GLFW`, `OPENGL2_GLFW`, `OPENGL3_WIN32`)** read the back buffer with
  `glReadPixels` and flip rows to top-left;
- **Direct3D 11 (`DX11_WIN32`)** copies the swap-chain back buffer to a staging texture and maps it;
- **Direct3D 12 (`DX12_WIN32`)** copies the back buffer into a readback buffer with a row-pitch
  alignment of 256 bytes and maps it;
- **Vulkan (`VULKAN_GLFW`)** transitions the acquired swap-chain image to transfer source, copies it
  into a host-visible buffer, restores the present layout and converts B8G8R8A8 to RGBA8.

On window resize or a fullscreen/windowed switch the D3D11 and D3D12 displays wait for queued
frames, release the render targets, call `IDXGISwapChain::ResizeBuffers` and recreate them to match
the new client size; without this the back buffer keeps its old size and both rendering/fonts and
mouse coordinates drift. Fullscreen geometry (windowed position/size, and maximized state on GLFW)
is saved on entry and restored on exit.

All display modules share `dist/distimgui_screenshot.h` (`distimgui_save_bmp_rgba`) for BMP output.
In backend-plugin builds the screenshot functions are exported/renamed like all other display
entry points and dispatched by the runtime backend registry.

**HiDPI coordinates:** `ImGuiIO::DisplaySize` stays in window/screen coordinates (as set by the
Dear ImGui GLFW/Win32 backend) and `DisplayFramebufferScale` carries the framebuffer/window ratio;
the display modules must not overwrite `DisplaySize` with the framebuffer size. Rendering and
mouse input then share one coordinate space on scaled displays (both GLFW and Win32 displays enable
per-monitor DPI awareness).

```cpp
// Schedule from inside the UI callback; the file is written by the following present.
app.runner.RequestScreenshot("debug/shot.bmp");

// Or use the raw display API and read pixels later:
distimgui_display_screenshot(display, nullptr);
// ... after a frame was presented ...
std::vector<unsigned char> rgba;
int w = 0, h = 0;
if (distimgui_display_screenshot_rgba(display, nullptr, 0, &w, &h) == 0) {
    rgba.resize(static_cast<size_t>(w) * h * 4);
    distimgui_display_screenshot_rgba(display, rgba.data(), static_cast<int>(rgba.size()), &w, &h);
}
```

## 3. `distimgui::Runner`

Header: `include/sdk/distimgui_runner.hpp` (header-only, C++11).

```cpp
#include "sdk/distimgui_runner.hpp"

int main() {
    distimgui::RunnerParams params;
    params.window.title = "my app";
    params.window.width = 1280;
    params.window.height = 720;
    params.backend = "";                // empty: first registered (DX11_WIN32 on Windows, OPENGL3_GLFW on Linux)
    params.font_driver = "stb_truetype"; // empty: default rasterizer
    params.show_gui = [] {
        ImGui::Begin("hello");
        ImGui::Text("packing: %s", DISTIMGUI_PACKING_NAME);
        ImGui::End();
    };
    return distimgui::Run(params);
}
```

`RunnerParams`:

| Field | Meaning |
|---|---|
| `window.title`, `window.width`, `window.height` | Window description |
| `window.visible` | `false` for hidden/automated runs |
| `window.viewports` | Enable multi-viewport |
| `window.docking` | Enable docking config flag |
| `window.fullscreen` | Start in fullscreen (saves/restores windowed geometry) |
| `backend` | Initial backend name (`OPENGL3_GLFW`, `DX11_WIN32`, ...); empty keeps the first registered backend (the build default is `DX11_WIN32` on Windows and `OPENGL3_GLFW` on Linux) |
| `font_driver` | Initial rasterizer (`stb_truetype`, `freetype`); empty keeps default |
| `ini_filename` | ImGui ini path; empty disables ini |
| `setup_fonts` | Optional callback after context/rasterizer/default font, for adding fonts |
| `show_gui` | Per-frame UI callback (called between `ImGui::NewFrame()` and `ImGui::Render()`) |
| `plugin_recovery` | Optional callback invoked after a plugin boundary error was recovered; receives path, module id and the `"plugin disabled after error: ..."` status |

### 3.1 Lifecycle API

| Method | Description |
|---|---|
| `Initialize()` | Create context, apply font driver, set host services caps, select backend, create display. Idempotent. |
| `Run()` | `Initialize()`, loop frames until window closes or `Stop()`, `Shutdown()`. Returns 0 on success. |
| `BeginFrame()` / `EndFrame()` | Manual frame control (for integration with another engine loop) |
| `IsRunning()` / `IsInitialized()` / `Display()` / `Error()` | State and active display |
| `Stop()` | Request exit from `Run()` |
| `IsFullscreen()` / `RequestFullscreen(bool)` / `ToggleFullscreen()` | Fullscreen/windowed switching (queued; applied after the current frame; restores windowed position/size on exit) |
| `Shutdown()` | Unload plugins, destroy display, reset host services and ImGui context. Called by destructor. |
| `CreateTexture(pixels, w, h, format, &error)` | Driver-independent texture creation from any `DISTIMGUI_TEXTURE_*` format; returns opaque `distimgui_texture_id` (0 on error) |
| `UpdateTexture(id, pixels, bytes, &error)` | Replaces all pixels using the format passed at creation |
| `DestroyTexture(id)` | Releases a texture through the host texture pipeline |
| `DrawImage(id, x0, y0, x1, y1, u0, v0, u1, v1, tint)` | Draws a host texture in the current window draw list |
| `DisabledPluginCount/Path/Status()` | Disabled plugins and the mandatory `"plugin disabled after error: ..."` status after recovery |
| `FrameCorrupted()` | True when a plugin boundary error aborted the current frame; `EndFrame()` performs recovery |

### 3.2 Runtime switching

```cpp
// Visual backend (queued; applied after the current frame has been presented, so the old display
// is destroyed with its own backend still selected):
if (ImGui::BeginCombo("Driver", runner.CurrentBackend())) {
    for (int i = 0; i < runner.BackendCount(); i++) {
        const char* name = runner.BackendName(i);
        if (ImGui::Selectable(name, std::strcmp(name, runner.CurrentBackend()) == 0))
            runner.RequestBackend(name);
    }
    ImGui::EndCombo();
}

// Font rasterizer (queued; applied after present; both stb_truetype and freetype must be linked
// into the process / registered by the font modules or font plugin DLLs):
if (ImGui::BeginCombo("Rasterizer", runner.CurrentFontDriver())) {
    for (int i = 0; i < runner.FontDriverCount(); i++) {
        const char* name = runner.FontDriverName(i);
        if (ImGui::Selectable(name, std::strcmp(name, runner.CurrentFontDriver()) == 0))
            runner.RequestFontDriver(name);
    }
    ImGui::EndCombo();
}
```

When the backend changes, `Runner` destroys the display with the old backend still selected,
selects the new backend, creates the new display, invalidates host textures
(`distimgui_host_services_invalidate_textures()`) and keeps the ImGui context and loaded plugins
alive. If creating the new display fails it tries to restore the previous backend and continues
with the error in `Error()`.

### 3.3 Plugin loading

```cpp
std::string error;
if (!runner.LoadPlugin("libdistimgui_mywidget_iplugin.dll", &error)) {
    // error explains the refusal (services mismatch, bad ABI, missing file, ...)
}
const distimgui_plugin_info* info = runner.PluginInfo(path);
const char* manifest = runner.PluginManifest(path);
runner.UnloadPlugin(path);
```

`LoadPlugin` opens the isolated/trusted plugin through `dist_imgui_loader`, initializes it with
`distimgui_host_services_instance()` and keeps the handle. `UnloadPlugin` calls loader shutdown
(which invokes `before_unload`, `shutdown`, and unregisters widget-tunnel tables) and closes the
DLL. `UnloadAllPlugins()` is called by `Shutdown()`. Per frame `Runner` invokes trusted plugin
hooks in order: `begin_frame`, `frame`, `end_frame`. A boundary exception aborts the frame
(`FrameCorrupted()`); `EndFrame()` unloads the failing plugin, recreates the display and ImGui
context, calls `recover()` on the remaining plugins (their state is preserved and their private
`GImGui` is rebound without reloading), invokes `plugin_recovery`, and draws a "Plugin status"
window containing the mandatory `plugin disabled after error: <module>: <reason>` text.

### 3.4 Textures

All six drivers expose the same texture contract (`dist/distimgui_render_caps.h`,
`dist/distimgui_texture.h`, ADR 0024). Formats: RGBA8/RGBA32, Alpha8, BGRA8, RGB8, BGR8, GRAY8,
RGBA32F, RGB32F, GRAY32F, RGBA16, GRAY16. The host converts to RGBA32 and updates Dear ImGui's
`ImTextureData`, so Vulkan uploads are deferred through the frame texture pipeline. Unknown
formats return an error; `distimgui_texture_convert()` performs CPU conversion separately.

```cpp
unsigned char bgra[] = { /* width*height*4 */ };
std::string error;
distimgui_texture_id texture = runner.CreateTexture(bgra, width, height, DISTIMGUI_TEXTURE_BGRA8, &error);
runner.DrawImage(texture, x, y, x + w, y + h);
runner.UpdateTexture(texture, new_bgra, sizeof(new_bgra));
runner.DestroyTexture(texture);
```

### 3.5 Screenshots

```cpp
runner.RequestScreenshot("shot.bmp");  // next present captures and writes BMP
std::vector<unsigned char> rgba;
int w = 0, h = 0;
if (runner.LastScreenshot(rgba, &w, &h)) { /* RGBA8, top-left origin */ }
```

## 4. In-tree `add_subdirectory`

Every public target is also available as an in-tree alias matching the installed package namespace
(`DistImgui::runtime`, `DistImgui::imgui_fonts_stb`, `DistImgui::backend_opengl3_glfw`, ...).
A parent project can therefore include `distributed_imgui` and widget plugin projects directly:

```cmake
set(SEPARATED_SHARED ON CACHE BOOL "" FORCE)
set(SINGLE_SHARED OFF CACHE BOOL "" FORCE)
set(BACKEND "OPENGL3_GLFW;DX11_WIN32" CACHE STRING "" FORCE)
set(BACKEND_PLUGIN ON CACHE BOOL "" FORCE)
add_subdirectory(../distributed_imgui distributed_imgui)

set(STATIC OFF CACHE BOOL "" FORCE)
set(SHARED OFF CACHE BOOL "" FORCE)
set(IPLUGIN ON CACHE BOOL "" FORCE)
add_subdirectory(path/to/widget_plugin widget_plugin)
```

The plugin CMake projects detect existing `DistImgui::runtime`/variables and skip
`find_package(DistImgui)`; they use the in-tree targets and include directories.
