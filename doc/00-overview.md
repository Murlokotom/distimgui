# 00. Overview

Status: draft
Stage: S1

## 1. Purpose

Dear ImGui is shipped as four `.cpp` files that the host application compiles and links directly.
That model is simple, but it has three consequences this project rejects:

- the library cannot be versioned, packaged and replaced independently of the host;
- a rendering driver cannot be swapped without recompiling the host;
- the library cannot be distributed as a set of artifacts with their own release cadence.

This project turns Dear ImGui into a **distributed build**: a set of functional modules that are
built, versioned and packaged independently, plus several composition variants that differ in how
those modules are linked and loaded.

## 2. Terminology

| Term | Meaning |
|---|---|
| **Functional module** | A unit with its own sources, public API, build target and package: `imgui_core`, `imgui_widgets`, `imgui_fonts`, `imgui_renderer_gl3`, `imgui_ext_implot`, ... |
| **Module boundary** | The place where two modules meet: a symbol export/import surface with an ABI contract. |
| **Composition variant** | A way of putting modules together into artifacts: monolithic DLL, static archive, per-module DLLs, hybrid. Numbered V1..V7. |
| **Profile** | A compile-time feature set (docking, demo, obsolete API, backends) that modules are configured with. |
| **Facade** | Generated headers that let a host use the plain `ImGui::` API while modules are loaded dynamically. Required only by V2. |
| **ABI hash** | A digest over the exact header bytes and build configuration; every module publishes it, the loader compares them. |
| **Golden demo** | The `imgui_demo` module run by a variant-agnostic host against a fixed baseline; the primary conformance test (ADR 0002). |
| **Single owner rule** | `imgui.cpp` is compiled into exactly one module of the process: `imgui_core`. |

## 3. Goals

1. Build each functional module independently, with its own CMake project and install/export set.
2. Support the composition variants V1..V7 with documented artifacts, build commands and limits.
3. Keep host source code looking like ordinary Dear ImGui in every variant that supports it.
4. Guarantee that a mismatched module is rejected at load time, not at the first UI frame.
5. Provide one conformance test (golden demo) that gates every variant.
6. Keep the design portable to Linux without redesign (same source, different linker flags).

## 4. Non-goals

- ABI stability across Dear ImGui versions. Upstream explicitly has none; modules are lockstep.
- Supporting MSVC in the primary matrix (`__declspec` import/export, `/DELAYLOAD`).
- Forking `imgui_draw.cpp` to extract a font rasterizer; the font module is a facade.
- Replacing the Dear ImGui API with an object-oriented wrapper.
- Supporting mobile platforms in the first version.

## 5. Platforms and toolchain

| Platform | Compiler | CRT | Status |
|---|---|---|---|
| Windows x64 | MinGW-w64 GCC 16.2 (UCRT64) | shared UCRT | primary |
| Windows x64 | MinGW-w64 Clang 23.1 | shared UCRT | primary |
| Linux x86_64 | GCC 13+ / Clang 18+ | glibc | target |
| macOS / MSVC | — | — | out of scope, ADR required to add |

Build system: CMake ≥ 4.5 + Ninja. MSVC is out of scope, which removes the need to patch the
Dear ImGui headers with `dllexport`/`dllimport` (see `02-abi-contract.md` §4).

## 6. Hard constraints discovered in the sources

These are measurements, not opinions. Details in `01-source-map.md`.

| Constraint | Evidence |
|---|---|
| `imgui.cpp` must be compiled once | `imgui.cpp:1572` defines `GImGui`; `imgui.cpp:1585` static allocators |
| Core and widgets are mutually dependent | widgets→core: `ItemAdd` ×51, `ItemSize` ×36; core→widgets: `BulletText` ×48, `Checkbox` ×21 |
| Fonts cannot be split out | 60 `ImFontAtlas::` methods inside `imgui_draw.cpp` |
| ImPlot/ImPlot3D need internal API | `implot_internal.h:41` includes `imgui_internal.h`; `GImGui` ×21, `ImRect` ×100 |
| Version numbers do not identify a build | master and docking 1.93.1 both report `19310` |
| Only one exported variable exists | `extern IMGUI_API ImGuiContext* GImGui` (`imgui_internal.h:235`) |

## 7. Deliverables

| Artifact | Content |
|---|---|
| Modules | one CMake project per functional module, buildable standalone |
| Variants | documented artifact sets V1..V7 with integration recipes |
| Facade | generated C ABI + C++ forwarders + loader (V2 only) |
| Test host | `dist_imgui_test_host`, variant-agnostic, runs the golden demo |
| Documentation | this directory |

## 8. Audience

- **Host application developers** who need to integrate a prebuilt ImGui variant.
- **Maintainers** who update the Dear ImGui reference tree and rebuild all modules.
- **Agents** working in this repository; their operational rules live in `../agents/`.
