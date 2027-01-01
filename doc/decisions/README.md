# Architecture Decision Records

Accepted decisions for the current build system and plugin model. Superseded decisions live in git
history.

| ADR | Title |
|---|---|
| [0001](0001-reference-source-docking-branch.md) | Primary reference source is the docking branch tag |
| [0002](0002-demo-as-conformance-test.md) | `imgui_demo` is the primary conformance test |
| [0003](0003-font-modules-via-fontloader.md) | Font rasterizers are registered through the font loader |
| [0004](0004-multiviewport-and-platform-split.md) | Platform and renderer are separate responsibilities |
| [0005](0005-core-widgets-dll-split.md) | Core and widgets stay in one runtime |
| [0008](0008-platform-owns-the-window.md) | The platform/display layer owns the window |
| [0012](0012-widget-call-tunnel.md) | Widget call tunnel |
| [0015](0015-cpp-standard-matrix.md) | C++11 contract floor, C++20 default |
| [0016](0016-vulkan-renderer-and-display.md) | Vulkan renderer and display backend |
| [0017](0017-sources-are-downloaded.md) | Third-party sources are supplied or downloaded and pinned |
| [0018](0018-isolated-plugins.md) | Isolated plugins: C ABI, host services, UI tunnel, broker |
| [0019](0019-build-system-options-and-packing-modes.md) | Orthogonal build options and packing modes |
| [0020](0020-plugin-modes-and-backends.md) | Backend/font plugins and three-mode widget plugins |
| [0021](0021-display-helpers-runner-screenshots.md) | Display helpers, Runner class and screenshots |
| [0022](0022-plugin-tunnel-shim-layout-parity.md) | Plugin tunnel shim mirrors host ImGui layout state |
| [0023](0023-trusted-imgui-plugins.md) | Trusted Dear ImGui plugins: generated function table, ABI probe, recovery |
| [0024](0024-driver-independent-textures.md) | Driver-independent texture API and Runner texture helpers |

## Acknowledgements

- [Dear ImGui](https://github.com/ocornut/imgui) — the upstream UI library whose architecture and
  plugin boundaries are documented by these decisions.
