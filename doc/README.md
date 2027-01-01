# Documentation index

All product documentation is written in English.

| File | Topic |
|---|---|
| [00-overview.md](00-overview.md) | Goals, terminology, scope, runner and plugin concepts |
| [01-source-map.md](01-source-map.md) | Source layout and module map |
| [02-abi-contract.md](02-abi-contract.md) | Module boundary contract, single owner and ABI hash |
| [05-build-system.md](05-build-system.md) | **Normative build options, packing modes, plugins, variants, sources and install** |
| [07-testing.md](07-testing.md) | Golden demo, parity, plugin tests and CI |
| [08-risks.md](08-risks.md) | Risk register |
| [09-roadmap.md](09-roadmap.md) | Current scope, capabilities and out-of-scope items |
| [10-build-variants-guide.md](10-build-variants-guide.md) | **Practical recipes**: how to enable each variant and what is installed |
| [11-widget-tunnel.md](11-widget-tunnel.md) | Widget call tunnel: slots, defaults, reflection, coverage |
| [13-cpp-standards.md](13-cpp-standards.md) | C++11 contract floor, C++20 default |
| [14-compatibility-matrix.md](14-compatibility-matrix.md) | Supported packings, backends, plugin modes and platforms |
| [15-installation.md](15-installation.md) | Installing and consuming distimgui and plugin packages (layout per variant) |
| [16-plugin-isolation.md](16-plugin-isolation.md) | **Plugin architecture**: host context/tunnel shim, calling plugins without headers, three plugin modes, broker |
| [17-runner-and-display.md](17-runner-and-display.md) | **Runner helper and display/screenshot API** (C++ application helper) |
| [decisions/README.md](decisions/README.md) | Architecture Decision Records |

## Acknowledgements

- [Dear ImGui](https://github.com/ocornut/imgui) — the upstream UI library and its
  [documentation](https://github.com/ocornut/imgui/tree/master/docs).
- [ImPlot](https://github.com/epezent/implot) and [ImPlot3D](https://github.com/brenocq/implot3d) —
  the optional plotting libraries.
- [GLFW](https://github.com/glfw/glfw), [FreeType](https://github.com/freetype/freetype) and
  [stb](https://github.com/nothings/stb) — platform, font and image support.
