# 07. Testing strategy

Status: draft
Stage: S1 (normative decision: ADR 0002)

The project has exactly one primary conformance test: the **golden demo**. Everything else is
supporting evidence.

## 1. Why the demo

`imgui_demo.cpp` in the reference tree (docking `v1.93.1`) contains:

| Metric | Value |
|---|---|
| lines | 10 767 |
| `ImGui::` calls | 4 330 |
| includes | `imgui.h` only |
| `DockSpace` / `ImGuiDockNode` usage | 82 / 16 |
| entry points | `ShowDemoWindow`, `ShowAboutWindow`, `ShowStyleEditor`, `ShowUserGuide` |

Because it includes only the public header, it exercises precisely the boundary this project
introduces, without depending on internal API. It is also the only realistic way to catch
layout drift between modules: a mismatched `ImGuiContext` still "works" for simple widgets and
fails somewhere deep in tables, docking or style editor.

## 2. Harness architecture

```
+---------------------------+      public facade only
|  dist_imgui_test_host     |--------------------------+
|  (variant-agnostic)       |                          |
|  - fixed env              |        +-----------------v-----------------+
|  - scripted input         |        |  V1 / V2 / V3 / V4 / V5 / V6 / V7 |
|  - draw data capture      |        |  loaded or linked at runtime      |
|  - canonicalization       |        +-----------------------------------+
|  - hash + compare         |
+---------------------------+
```

The host never sees internal API. If it cannot express something through the public surface, the
facade is incomplete — that is itself a test failure.

Environment is pinned: 1280×720, scale 1.0, `io.DeltaTime = 1/60`, one repository font, `C` locale,
no wall clock, `IniFilename = NULL`.

Platform/renderer for hash tests: `imgui_impl_null` (upstream describes it as a blind context with
no input and no output, and it sets a fixed timestep itself, `imgui_impl_null.cpp:61`).

## 3. Canonicalization

Per frame, the harness serializes:

- number of `ImDrawList`s;
- per list: vertex and index buffer sizes;
- vertices: `pos.x`, `pos.y`, `uv.x`, `uv.y`, `col` in buffer order;
- index buffer;
- commands: `ElemCount`, `ClipRect`, `TextureId`, `VtxOffset`, `IdxOffset`;
- counters: windows, draw lists, draw commands.

Then SHA-256. Output: one line per frame in `frames.sha256` plus an aggregate hash.

Why canonicalize instead of hashing raw memory: padding bytes in structs and allocator-dependent
ordering would make the test flaky for reasons unrelated to rendering behaviour.

## 4. Comparison levels

| Level | Applies to | Criterion |
|---|---|---|
| **strict** | same toolchain (gcc↔gcc, clang↔clang) | hashes byte-identical; gates variant parity |
| **tolerant** | across compilers/platforms | structure identical (draw lists, commands, vertex counts); coordinates/uv within epsilon |

Rationale: the demo uses `sinf`, `cosf`, `powf`, `sqrtf`; gcc and clang may differ in the last bit,
and FMA contraction differs. Structure differences are always defects; coordinate differences
within epsilon are reported, not "fixed" by editing the baseline.

## 5. Scripted input

Without input, half the API is not exercised. The sequence injects, deterministically:

- mouse move, click, drag (sliders, drag widgets, plots, docking drag);
- keyboard: tab navigation, text entry, shortcuts, shortcuts with modifiers;
- clipboard set/get round-trip;
- window focus/resize for multi-viewport paths.

Every input event is expressed through `io.AddMousePosEvent` / `AddKeyEvent` /
`AddInputCharactersUTF8`, never through the OS.

## 6. Test matrix

| Test | Scope | Gate |
|---|---|---|
| `smoke` | load, init, 60 frames, shutdown | every variant, every commit |
| `golden` | strict hash vs baseline | every variant, every commit |
| `parity` | all variants of one toolchain produce identical hashes | per stage S6 |
| `negative` | wrong ABI hash → refusal with a clear error | every loader variant (V2, V4, V5) |
| `heap` | 10 000 frames + 100 create/destroy cycles, RSS flat | every variant |
| `docking` | dock nodes, layout persistence between frames | every variant |
| `hot-reload` | module reload preserves or cleanly resets state | V2, V4 only |
| `gpu-smoke` | gl3/dx11 render 300 demo frames, no validation errors | local and nightly |
| `interactive` | human passes all demo sections | before releasing a variant |

## 7. Baseline management

- Baselines live in `tests/golden/`, small text files, committed.
- Updating requires the explicit `--update-golden` flag.
- A baseline change must be visible in the commit diff and justified in the commit message.
- Silent baseline replacement is a protocol violation, not a shortcut.

## 8. Acceptance criteria per variant

A variant is accepted only when all of the following hold:

1. `smoke`, `golden`, `heap`, `docking` pass;
2. `parity` against the reference variant of the same toolchain passes;
3. `--check-abi` reports a common hash across all loaded modules;
4. `ldd`/`ntldd` shows a single shared CRT;
5. the internal-export check from `02-abi-contract.md` §12 passes;
6. `interactive` demo pass is recorded in the stage notes.

## 9. Failure triage

Because hashes are stored per frame, a mismatch is localized:

1. find the first differing frame index;
2. check whether structure or coordinates differ (distinguishes a real defect from float noise);
3. for structure differences, bisect the demo sections by disabling them in the harness;
4. compare against the same variant built with the other compiler to separate
   "module boundary defect" from "toolchain difference".

## 10. Not a test

The following are explicitly **not** acceptance evidence: a program that "starts and shows
something", a screenshot alone, a successful link, a passing compile.
