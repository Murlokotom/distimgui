# 09. Roadmap

Status: draft
Stage: S1

Stages are sequential. Each stage has explicit exit criteria; a stage is not "done" because code
was written, but because its criteria pass.

## S0 — Reference sources (done)

Deliverables:

- `analysis/imgui` = `v1.93.1-docking` (`144727fa`), `analysis/imgui-1.93.1-master` = `v1.93.1`
  (`1ddd7ee1`) kept read-only;
- `hello_imgui/external/imgui` refreshed from the docking tree;
- `analysis/VERSIONS.md` with both commits and the measured delta;
- ADR 0001.

Exit criteria: docking markers present in the primary tree, absent in the master tree; version
delta documented.

## S1 — Documentation baseline (current)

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
- static split proves the module map: core and widgets are separate archives;
- no static CRT anywhere;
- the two font modules are distinguishable: all 300 frames differ.

## S3 — Internal export spike (done, negative on the original premise)

Deliverables:

- real DLL boundary: `imgui_runtime.dll` (core + widgets), `DISTIMGUI_SHARED_RUNTIME` option and
  `mingw-debug-shared` preset;
- measured internal export surface and the reason a per-module DLL split is impossible;
- isolated two-DLL data-import experiment;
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
- consumer executable contains no core copy and is 13× smaller than the static one;
- ABI hash identical; `GImGui` exported by the bundle.

## S5 — Facade and V2 manual loading (done)

Deliverables:

- `tools/gen_facade.py`: libclang-based generator of forwarders + API table (ADR 0006);
- `dist_imgui_dyn`: loader with single-symbol resolution and ABI hash verification;
- `DISTIMGUI_V2` option, `mingw-debug-v2` preset, `--negative-abi` test;
- `doc/03-facade.md`, `doc/04-variants/v2-monolithic-dll-dlopen.md`.

Exit criteria (met):

- the same host binary passes the golden demo with the library loaded at run time;
- the PE import table of the host contains no `libdist_imgui.dll`;
- 616 declarations forwarded; skipped declarations are reported, not silent;
- ABI mismatch is refused with status 5 (`negative_abi` test);
- renaming the DLL and pointing `DISTIMGUI_LIBRARY` at it works.

## S6 — Per-module variants (complete: V4, V5, V6, V7)

Deliverables so far:

- `DISTIMGUI_SHARED_MODULES` option and `mingw-debug-v4` preset: `imgui_runtime.dll` plus separate
  DLLs for demo, fonts, null renderer, GLFW platform, GL3 renderer and the external libraries;
- ImPlot 1.1 and ImPlot3D 0.5 vendored and packaged as real modules (`imgui_ext_implot`,
  `imgui_ext_implot3d`), one-way internal dependencies only;
- **`imgui_platform_win32` and `imgui_renderer_dx11`** as modules, with a Win32 + Direct3D 11 demo
  (`examples/demo_app_dx11`) that renders and is verified by framebuffer capture;
- demo and install layout extended to `exec/v4-modules-dll/` and `exec/*-dx11/`;
- `doc/04-variants/v4-modules-dll.md`, module pages.

Exit criteria met for V4:

- 4/4 tests pass with the **same** baselines as V1/V2/V3 — that is the parity gate;
- ABI hash identical across every loaded DLL;
- the interactive demo opens, shows ImPlot and ImPlot3D windows and exits with code 0.

- **V5** - done: runtime static in the executable, peripherals as plugins; explicit .def export
  (2446 symbols) and the two-pass bootstrap from ADR 0007.

- **V6** - done: static runtime and periphery, renderers as plugins; validated by a headless smoke\n  test that renders through the plugin.

- **V7** - done: compile-time minimal profile (no obsolete API, no demo module), validated by a\n  geometry smoke test; V7 is also the closing item of S6.

- **Window ownership** - done: the platform module creates the window (ADR 0008), the hot-swap demo\n  no longer includes GLFW, and every composition still passes.

Remaining after S6 (S7):
- **V6** — hybrid, only renderers as plugins;
- **V7** — compile-time profiles;
- an explicit cross-variant `parity` CTest target (today parity is implied by the shared baselines).

## S7 — Packaging and final documentation (partially done)

Deliverables:

- **CMake package**: ind_package(DistImgui CONFIG) with DistImgui:: targets, installed headers and a version file; verified by 	ests/package_consumer;
- **CPack ZIP** per variant (distimgui-<variant>-<version>-win64.zip);
- doc/08-risks.md;
- CPack archives per variant;
- local CI (	ools/run_ci.cmake): all seven compositions, cross-variant parity, package consumer, clone build;
- `doc/08-risks.md` finalized; all `planned` docs moved to `draft`/`review`/`accepted`.

Exit criteria: a clean machine can consume a packaged variant using only the documented steps.

## Open decisions

| Topic | Needed by | Status |
|---|---|---|
| `imgui_platform_glfw` in scope | S2 | **decided**: in scope, installed 3.5.1 (ADR 0004) |
| Multi-viewport support required in first release | S2 | **decided**: yes, from S2 (ADR 0004) |
| Delivery format | S7 | **decided**: CMake only (ADR 0004) |
| FreeType support | S2 | **decided**: two font modules (ADR 0003) |
| `imgui_platform_win32` | S6 | in scope |
