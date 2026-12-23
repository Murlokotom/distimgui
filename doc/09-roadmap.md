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

## S3 — Internal export spike

Deliverables:

- two real DLLs: `imgui_core.dll` + `imgui_widgets.dll`;
- `GImGui` imported across the boundary (auto-import) — or the documented glue fallback;
- measurement report: which of the 563 internal symbols are actually needed by widgets and
  external libraries.

Exit criteria: golden demo passes identically to the V3 baseline (strict hash), with widgets in a
separate DLL. This stage decides the ABI mechanism for V4/V5; `doc/04-variants/v4.md` is written
only after it.

## S4 — V1 monolithic DLL

Deliverables: `dist_imgui.dll` + import library, export-all, `doc/04-variants/v1-monolithic-dll.md`.

Exit criteria: golden and parity (against V3 of the same toolchain) pass; host integration example
in the doc compiles.

## S5 — Facade and V2 manual loading

Deliverables:

- generator producing the C ABI table and C++ forwarders from `imgui.h` (clang AST);
- loader with hash verification, error reporting, unload;
- `doc/03-facade.md`, `doc/04-variants/v2-monolithic-dll-dlopen.md`, ADR on generator strategy.

Exit criteria:

- the same `dist_imgui_test_host` binary passes golden against V2 without recompilation;
- `--check-abi` negative test fails cleanly on an injected hash mismatch;
- facade coverage report shows every public function forwarded.

## S6 — Per-module variants

Deliverables:

- V4 (dynamic core), V5 (static core), V6 (hybrid plugins), V7 (compile-time profiles);
- `imgui_renderer_gl3`, `imgui_renderer_dx11`, `imgui_platform_win32`, `imgui_ext_implot`,
  `imgui_ext_implot3d` as modules;
- `parity` test across all variants of one toolchain.

Exit criteria: parity hashes identical across V1..V6; every variant passes the acceptance criteria
from `07-testing.md` §8.

## S7 — Packaging and final documentation

Deliverables:

- CMake config packages and install/export sets per module;
- CPack archives per variant;
- full test matrix in CI (MinGW gcc, MinGW clang, Linux gcc, Linux clang);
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
