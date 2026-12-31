# 01. Source map

```
include/
  dist/       public runtime interfaces (display, fonts, backend, demo, plot wrappers, module ABI,
              screenshot/BMP helper)
  host/       host services v7, UI tunnel v6, broker protocol, C ABI/trusted plugin descriptors
  loader/     isolated plugin loader API
  tunnel/     widget call tunnel API
  sdk/        header-only C++ helpers: distimgui_runner.hpp (Runner), distimgui_client.hpp (Call),
              distimgui_manifest.hpp (manifest discovery), distimgui_sdk.hpp,
              distimgui_broker_client.hpp
  renderer/   renderer capability struct
  custom/     example custom widget header
  vulkan/     Vulkan helper header
modules/
  dist_imgui_abi/              ABI hash, version, profile and feature query
  dist_imgui_backend/          backend registry and runtime display dispatcher (incl. screenshots)
  dist_imgui_screenshot/       uncompressed BMP writer shared by display backends
  imgui_demo/                  demo window helper compiled into the runtime
  imgui_fonts_stb/             stb_truetype rasterizer registration
  imgui_fonts_freetype/        FreeType rasterizer registration
  imgui_fonts_registry/        rasterizer registry and distimgui_fonts_apply()
  imgui_renderer_null/         always-available headless renderer/platform
  imgui_platform_glfw/         GLFW platform module
  imgui_platform_win32/        Win32 platform module
  imgui_renderer_gl3/          OpenGL 3 renderer module
  imgui_renderer_gl2/          OpenGL 2 legacy renderer module
  imgui_renderer_dx11/         Direct3D 11 renderer module
  imgui_renderer_dx12/         Direct3D 12 renderer module
  imgui_renderer_vulkan/       Vulkan renderer module
  imgui_display_glfw_gl3/      combined GLFW display for OPENGL3_GLFW and OPENGL2_GLFW (glReadPixels)
  imgui_display_win32_gl3/     combined Win32/WGL display for OPENGL3_WIN32 (glReadPixels)
  imgui_display_win32_dx11/    combined Win32 display for DX11_WIN32 (D3D11 staging screenshot)
  imgui_display_win32_dx12/    combined Win32 display for DX12_WIN32 (D3D12 readback screenshot)
  imgui_display_glfw_vulkan/   combined display for VULKAN_GLFW
  imgui_ext_implot/            ImPlot wrapper
  imgui_ext_implot3d/          ImPlot3D wrapper
  imgui_custom_widgets/        custom widget example used by tunnel tests
src/
  loader/          C ABI plugin loader (also unregisters tunnel module on shutdown)
  host_services/   host services v7, UI tunnel v6, texture conversion host side
  widget_tunnel/   widget call tunnel registry and client
  broker_client/   out-of-process plugin broker client (Windows)
  broker/          broker executable sources (Windows)
example/simple/    demo application (Runner, backend selection, demo windows)
example/hard/      standard multi-plugin example (Lua-driven isolated widget plugins)
example/trusted_iplugin/  trusted Dear ImGui demo plugin example (TRUSTED_IMGUI isolation)
template/          minimal plugin template with STATIC, SHARED and IPLUGIN modes
tests/             golden hosts, isolated-plugin, broker, tunnel and registry tests
tools/
  configure.py     configuration-addressed build directory wrapper
  gen_tunnel.py    generated Dear ImGui tunnel table (libclang)
  check_isolated.py, check_links.py, scan_secrets.py
cmake/
  vendor_pins.cmake, DistImguiConfig.cmake.in, check_shared_crt.cmake,
  DistImguiRuntimeDeps.cmake (install-time Windows runtime DLL copy)
third_party/fonts/ test font (Hack-Regular.ttf)
```

Third-party source checkouts/archives are not stored in the repository; they are supplied by
`IMGUI_DIR`/`IMPLOT_DIR`/`IMPLOT3D_DIR` or downloaded into `CACHE_DIR`.
