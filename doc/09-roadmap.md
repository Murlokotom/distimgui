# 09. Roadmap

Status: accepted
Stage: S7 (complete)

Stages are sequential. Each stage has explicit exit criteria; a stage is not "done" because code
was written, but because its criteria pass.

## S0 — Reference sources (done)

Deliverables:

- `analysis/imgui` = `v1.93.1-docking` (`144727fa`), `analysis/imgui-1.93.1-master` = `v1.93.1`
  (`1ddd7ee1`) kept read-only;
- `hello_imgui/external/imgui` refreshed from the docking tree;
- `analysis/VERSIONS.md` with both commits and the measured delta;
- ADR 0001.

Exit criteria: docking markers present in the primary tree, absent in the master tree; the version
delta documented.

## S1 — Documentation baseline (done)

Deliverables: `00-overview.md`, `01-source-map.md`, `02-abi-contract.md`, `07-testing.md`,
`09-roadmap.md`, ADR 0002.

Exit criteria:

- every module boundary has a measured justification;
- the ABI contract answers: single owner, export strategy, CRT, ABI hash inputs, init order,
  docking handling, error handling, forbidden list;
- the test strategy defines one primary gate.

## S2 — Build skeleton and V3 static baseline (done)

Deliverables:

- one CMake project per module, buildable standalone;
- presets `mingw-debug`, `mingw-release`, `clang-debug`;
- modules as static archives: `dist_imgui_abi`, `imgui_core`, `imgui_widgets`, `imgui_demo`,
  `imgui_fonts_stb`, `imgui_fonts_freetype`, `imgui_renderer_null`, `imgui_platform_glfw`,
  `imgui_renderer_gl3`;
- golden demo harness: fixed environment, scripted input, draw data + texture pixels capture,
  SHA-256, per-font-module baselines;
- `doc/05-build-system.md`, `doc/04-variants/v3-monolithic-static.md`, `doc/06-modules/*`.

Exit criteria (met):

- `abi_stb`, `abi_freetype`, `golden_stb`, `golden_freetype` pass under gcc and clang;
- the static split proves the module map: core and widgets are separate archives;
- no static CRT anywhere;
- the two font modules are distinguishable: all 300 frames differ.

## S3 — Internal export spike (done, negative on the original premise)

Deliverables:

- a real DLL boundary: `imgui_runtime.dll` (core + widgets), `DISTIMGUI_SHARED_RUNTIME` option and
  `mingw-debug-shared` preset;
- the measured internal export surface and the reason a per-module DLL split is impossible;
- an isolated two-DLL data-import experiment;
- ADR 0005.

Exit criteria (met):

- mechanism validated: `-Wl,--export-all-symbols` + auto-import, including data import;
- no duplicated core in the consumer (auto-import thunks only, verified by disassembly);
- golden demo passes **the same** baselines as V3, byte for byte, in the shared build;
- ABI hash identical across all modules;
- result recorded: `imgui_widgets` cannot be a separate DLL; it ships inside `imgui_runtime`.

## S4 — V1 monolithic DLL (done)

Deliverables:

- `dist_imgui` bundle target: one shared library with core, widgets, demo, null renderer, GLFW
  platform, GL3 renderer and one font module;
- `DISTIMGUI_MONOLITHIC` option, `DISTIMGUI_BUNDLE_FONT` (stb|freetype), `mingw-debug-v1` preset;
- `doc/04-variants/v1-monolithic-dll.md`.

Exit criteria (met):

- both flavours pass their golden baselines, byte-identical to V3;
- the consumer executable contains no core copy and is 13x smaller than the static one;
- ABI hash identical; `GImGui` exported by the bundle.

## S5 — Facade and V2 manual loading (done)

Deliverables:

- `tools/gen_facade.py`: libclang-based generator of forwarders and the API table (ADR 0006);
- `dist_imgui_dyn`: loader with single-symbol resolution and ABI hash verification;
- `DISTIMGUI_V2` option, `mingw-debug-v2` preset, `--negative-abi` test;
- `doc/03-facade.md`, `doc/04-variants/v2-monolithic-dll-dlopen.md`.

Exit criteria (met):

- the same host binary passes the golden demo with the library loaded at run time;
- the PE import table of the host contains no `libdist_imgui.dll`;
- 616 declarations forwarded; skipped declarations are reported, not silent;
- an ABI mismatch is refused with status 5 (`negative_abi` test);
- renaming the DLL and pointing `DISTIMGUI_LIBRARY` at it works.

## S6 — Per-module variants (done: V4, V5, V6, V7)

Deliverables:

- **V4** — `DISTIMGUI_SHARED_MODULES` and the `mingw-debug-v4` preset: `imgui_runtime.dll` plus a
  DLL per peripheral module;
- **V5** — runtime static in the executable, peripherals as plugins; explicit `.def` export
  (2446 symbols) and the two-pass bootstrap from ADR 0007;
- **V6** — static runtime and periphery, renderers and plot libraries as plugins, validated by the
  hot-swap demo (`switch_smoke`);
- **V7** — compile-time `minimal` profile: no obsolete API, no demo module, validated by a geometry
  smoke test;
- ImPlot 1.1 and ImPlot3D 0.5 vendored and packaged as real modules (one-way internal dependency);
- `imgui_platform_win32` and `imgui_renderer_dx11` as modules, with a Win32 + Direct3D 11 demo;
- **window ownership**: the platform module creates the window (ADR 0008);
- demo and install layout extended to `exec/<variant>/`.

Exit criteria (met):

- every composition passes the **same** golden baselines (V1, V2, V3, V4, V5) or its own smoke test
  (V6, V7);
- ABI hash identical across every loaded module;
- the interactive demos and the hot-swap demo exit with code 0.

## S7 — Packaging and final documentation (done)

Deliverables:

- **CMake package**: `find_package(DistImgui CONFIG)` with `DistImgui::` targets, installed headers
  and a version file; verified by `tests/package_consumer`;
- **CPack ZIP** per variant (`distimgui-<variant>-<version>-win64.zip`);
- **local CI** (`tools/run_ci.cmake`): all seven compositions, cross-variant parity, package
  consumer, clone build;
- **shared-CRT test** in every composition (`shared_crt`);
- `doc/08-risks.md`, `doc/10-build-variants-guide.md`.

Exit criteria (met): a clean clone builds and passes; an installed package is consumable with the
documented steps only.

## S8 — Dynamic loading and the display layer (in progress)

Themes: hide the graphics library behind a display module, make module loading a one-call helper,
allow external modules as DLLs even in a static build, and expose widget drawing over a C-ABI
tunnel.

| Step | Deliverable | Status |
|---|---|---|
| S8-1 | `dist_imgui_loader` with typed handles per module kind (ADR 0009) | done: hot-swap demo migrated, 560 → 436 lines |
| S8-2 | display modules (ADR 0010): `glfw+gl3` and `win32+dx11`; `demo_display` has no GL/DX headers | done |
| S8-3 | static build with external modules as DLLs (ADR 0011) | done: `external_plugin` test, 20 058 vertices through the plugin |
| S8-4 | widget tunnel (ADR 0012): 284 generated adapters, prefix+defaults, `describe()`, overloads; `tunnel_parity` hashes identical | done |
| S8-5 | custom widget through the tunnel: `GradientButton` in `imgui_custom_widgets`, `tunnel_custom` hashes identical | done |
| S8-6 | documentation (ADR 0009-0012, `11-widget-tunnel.md`) and CI: the new tests run in every composition | done |

## S10 — Identity, compatibility, standards, vendor modes (in progress)

| Step | Deliverable | Status |
|---|---|---|
| S10-1 | module identity v2: `module_id`, build fingerprint, capabilities, `module_identities` test (ADR 0013) | done |
| S10-2 | declared compatibility ranges, compile-time guards, loader policies `exact`/`range`/`any` | done |
| S10-3 | `distimgui_loader_open_by_id` and `distimgui_loader_module_info` | done |
| S10-4 | C++11/17/20 matrix (ADR 0015): 12/12 in each, identical golden hashes | done |
| S10-5 | vendor modes `vendored/external/download`, integrity lock, 41 files (ADR 0014) | done |
| S10-6 | compatibility matrix: 1.92.1, 1.92.9b, 1.93.1 pass; 1.92.0 and 1.91.9b rejected with a clear error | done |
| S10-7 | Vulkan renderer and display module (ADR 0016): `demo_display_vulkan_smoke` renders on a real device | done |

### S10 outcome

All ten steps are done and measured: identity and ranges (ADR 0013), the C++ standard matrix
(ADR 0015), vendor modes and the integrity lock (ADR 0014), the compatibility matrix over 1.92.1,
1.92.9b and 1.93.1, and Vulkan (ADR 0016). The remaining stage is the Linux port (S9), which needs a
WSL2 distribution.

## S11 — Publication preparation

| Step | Deliverable | Status |
|---|---|---|
| S11-1 | third-party trees leave the repository; `download` becomes the default (ADR 0017) | done |
| S11-2 | `template/`: an out-of-tree module with visual elements, its tunnel table and a display app | done |
| S11-3 | `doc/15-installation.md` and a package check of the template in CI | done |
| S11-4 | fix the package config that skipped `find_dependency` (the exported targets referenced OpenGL without it) | done |

## Version 0.2 — isolated plugins

| Step | Deliverable | Status |
|---|---|---|
| 0.2-A | host services table (`include/host/distimgui_host.h`), implementation `dist_imgui_host_services` | done |
| 0.2-B | isolated plugin descriptor, JSON manifest, loader support, `distimgui_add_isolated_plugin`, example `acme.gauge` (gauge + texture badge), capability refusal, GCC-host + Clang-plugin check | done |
| 0.2-C-1 | C mirror of the frame (`distimgui_draw_data`), renderer plugin contract, record renderer digest parity | done |
| 0.2-C-2 | isolated GL3 renderer plugin (no ImGui header, own GL loader/shader, GCC and Clang builds): pixel parity with the in-tree renderer (`59e7389a`) | done |
| 0.2-D | isolated display plugin: input services (v2) and the frame protocol `begin_frame`/`present`; GLFW+GL3 display plugin; host without GLFW/OpenGL drives it | done |
| 0.2-E-1 | broker process + widget calls over shared memory: gauge drawn through IPC hashes identically (`0a61aa8b`), `tests/broker_gauge` | done |
| 0.2-E-2 | display plugin over IPC: FRAME_BEGIN input collection and FRAME_PRESENT frame block (8 MiB shared memory), `tests/broker_display` | done |
| 0.2-E-3 | crash detection via the process handle, broker restart (display textures re-sent), in/out argument write-back, `tests/broker_crash` | done |
| 0.2-F | manifest JSON reader (`sdk/distimgui_manifest.hpp`), `distimgui_renderer_caps()` in every renderer module, services v3 `io_set_framebuffer_scale` | done |

## Version 0.3 (in progress)

| Step | Deliverable | Status |
|---|---|---|
| 0.3-A | host services v4: input snapshot (`io_get_state`), clipboard (`io_get_clipboard`/`io_set_clipboard`), mesh drawing (`draw_mesh`); v5: UI tunnel (`distimgui_ui_tunnel`, `host->ui`) version 4 (195 calls) with windows/menus/popups, Image/ImageButton, font registration and metrics, full style copy, polylines, channels, value-based input widgets and host-owned InputText, tables, tabs, combos, polygons/ellipses, state storage and text with an explicit font; UI tunnel proxied over the broker process (`UI_CALL`/`UI_REPLY`, 8 MiB block, protocol v3, large texture uploads); append-only loader compatibility; `tests/host_services_v5` | done |
| 0.3-B | CMake build organisation rework (module/target structure, presets, install layout) | planned |
| 0.3-C | build documentation: a maximally detailed reference of the CMake organisation, targets, presets, variants and install layout | planned |
| 0.3-D | out-of-tree plugins in their own repositories: `DistImGuiColorTextEdit`, `DistVisualNodeSystem` and `DistImGuiRichMd` (unmodified upstream sources, Dear ImGui calls through the UI tunnel; VisualNodeSystem and RichMd also run in the broker) | in progress (outside this repository) |

## Open decisions

| Topic | Needed by | Status |
|---|---|---|
| `imgui_platform_glfw` in scope | S2 | decided: in scope (ADR 0004) |
| Multi-viewport required in the first release | S2 | decided: yes, from S2 (ADR 0004) |
| Delivery format | S7 | decided: CMake only (ADR 0004) |
| FreeType support | S2 | decided: two font modules (ADR 0003) |
| `imgui_platform_win32` | S6 | decided: in scope, consumes an existing HWND |
| Linux build | S8 | proposed, not started |

## Ideas beyond S7

Collected, not designed, not promised:

- **Linux composition**: GCC/Clang, `.so`, `-rdynamic` instead of the `.def` export, and the ELF
  variant of the facade loader. The module map and the contract are portable; the packaging and the
  plugin bootstrap are not.
- **Hot reload of the runtime** in V2/V5: the loader already verifies hashes and resolves symbols;
  whether the ImGui context survives a module reload is an open question.
- **Renderer-owned window**: the remaining half of the hello_imgui model (ADR 0008 keeps the platform
  as the owner).
- **CI on a hosted runner**: `tools/run_ci.cmake` is the entry point.
- **More external modules**: node editor, docking layout serialisation.
- **Out-of-tree `DistImGuiColorTextEdit` plugin** (separate repository, not part of distimgui): an
  isolated widget plugin built on `goossens/ImGuiColorTextEdit`. The upstream sources stay
  unmodified in a `third_party/` tree; a thin abstraction layer above them exposes an ImGui-like C
  ABI through the host services (`ShowEditor`, configuration, language/colour setup), so callers get
  functions instead of classes. All classes, containers and allocations live inside the plugin; the
  host only passes primitives by value and receives drawing through the services table (or through
  the broker process). First acceptance test for whether a non-trivial third-party widget fits the
  isolated contract without patching upstream.
