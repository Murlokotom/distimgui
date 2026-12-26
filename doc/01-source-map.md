# 01. Source map

```
include/
  dist/       public runtime interfaces (display, fonts, backend, demo, plot wrappers, module ABI)
  host/       host services v5, UI tunnel v4, broker protocol, C ABI plugin descriptor
  loader/     isolated plugin loader API
  tunnel/     widget call tunnel API
  sdk/        header-only C++ helpers (tunnel client, manifest parser, broker client, plugin SDK)
  renderer/   renderer capability struct
  custom/     example custom widget header
  vulkan/     Vulkan helper header
modules/
  dist_imgui_abi/              ABI hash, version, profile and feature query
  dist_imgui_backend/          backend registry and runtime display dispatcher
  imgui_demo/                  demo window helper compiled into the runtime
  imgui_fonts_stb/             stb_truetype rasterizer registration
  imgui_fonts_freetype/        FreeType rasterizer registration
  imgui_fonts_registry/        rasterizer registry and distimgui_fonts_apply()
  imgui_renderer_null/         always-available headless renderer/platform
  imgui_platform_glfw/         GLFW platform module
  imgui_platform_win32/        Win32 platform module
  imgui_renderer_gl3/          OpenGL 3 renderer module
  imgui_renderer_dx11/         Direct3D 11 renderer module
  imgui_renderer_vulkan/       Vulkan renderer module
  imgui_display_glfw_gl3/      combined display for OPENGL3_GLFW
  imgui_display_win32_dx11/    combined display for DX11_WIN32
  imgui_display_glfw_vulkan/   combined display for VULKAN_GLFW
  imgui_ext_implot/            ImPlot wrapper
  imgui_ext_implot3d/          ImPlot3D wrapper
  imgui_custom_widgets/        custom widget example used by tunnel tests
src/
  loader/          C ABI plugin loader
  host_services/   host services v5 and UI tunnel v4
  widget_tunnel/   widget call tunnel registry and client
  broker_client/   out-of-process plugin broker client
  broker/          broker executable sources
examples/          demo application (runtime API, backend selection, demo windows)
tests/             golden hosts, isolated-plugin, broker, tunnel and registry tests
tools/
  configure.py     configuration-addressed build directory wrapper
  gen_tunnel.py    generated Dear ImGui tunnel table (libclang)
  check_isolated.py, check_links.py, scan_secrets.py
cmake/
  vendor_pins.cmake, DistImguiConfig.cmake.in, check_shared_crt.cmake
third_party/fonts/ test font (Hack-Regular.ttf)
```

Third-party source checkouts/archives are not stored in the repository; they are supplied by
`IMGUI_DIR`/`IMPLOT_DIR`/`IMPLOT3D_DIR` or downloaded into `CACHE_DIR`.
