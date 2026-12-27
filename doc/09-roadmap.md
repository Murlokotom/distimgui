# 09. Roadmap and follow-up ideas

Completed:

- orthogonal build options (`SINGLE_STATIC`, `SINGLE_SHARED`, `SEPARATED_SHARED`,
  `INCLUDE_IMPLOT`, `INCLUDE_IMPLOT3D`, `BACKEND`, `BACKEND_PLUGIN`, `FONT_PLUGIN`,
  `IPLUGIN_SUPPORT`, `EXAMPLE`, source directories, cache directory);
- configuration-addressed `Build<16 hex>` wrapper;
- three-mode plugin repositories (`STATIC`/`SHARED`/`IPLUGIN`) with CMake package validation,
  per-mode examples/tests and parity checks;
- plugin-side UI-tunnel shim parity fixes (fake `ImGuiWindow::DC.IsSameLine` tracking and exact
  geometry parity between direct and isolated modes);
- display screenshot support (BMP/RGBA capture in OpenGL and Direct3D displays, dispatched per backend);
- backend implementations for all recognized names: `OPENGL3_GLFW`, `OPENGL2_GLFW`,
  `OPENGL3_WIN32`, `DX11_WIN32`, `DX12_WIN32`, `VULKAN_GLFW`;
- `distimgui::Runner` helper (header-only window/frame runner, runtime backend and font
  switching, plugin load/unload, screenshots);
- Linux GCC/Clang compilation and tests (Windows-only broker omitted).

Follow-up ideas (not part of the current contract):

- `SINGLE_STATIC` hosting of unisolated backend/font plugins;
- POSIX broker process (currently Windows named shared memory/events);
- automated plugin-repository CI against a freshly installed package on Windows and Linux.
