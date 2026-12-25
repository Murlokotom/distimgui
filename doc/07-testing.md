# 07. Testing strategy

Status: draft
Stage: S2 (harness implemented, see `tests/host/`)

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

Pinned environment: 1280×720 (enforced by the host over the backend's own default), scale 1.0,
`io.DeltaTime = 1/60`, one explicit repository TTF, `C` locale, no wall clock,
`IniFilename = NULL`.

Platform/renderer for hash tests: `imgui_impl_null`. It describes itself as a blind context with
no input and no output and sets a fixed timestep (`imgui_impl_null.cpp:61`).

## 3. Font module must prove itself

Two font modules exist (ADR 0003) and the test must be able to tell them apart. Two traps were
measured and are handled:

1. **The built-in pixel font cannot distinguish rasterizers.** With ProggyClean at 13 px,
   `stb_truetype` and FreeType produced **300/300 identical frames**. The harness therefore loads a
   scalable face (`third_party/fonts/Hack-Regular.ttf`, 22 px) and makes it `io.FontDefault`.
2. **The 1.92+ atlas bakes glyphs on demand.** A font that is never used produces no pixels, so an
   unused scalable face also yields identical output. This is why it must be the default font.

Additionally the host asserts the installed loader name:

| Module | Expected `ImFontAtlas::FontLoaderName` prefix |
|---|---|
| `imgui_fonts_stb` | `stb_truetype` |
| `imgui_fonts_freetype` | `FreeType` (full name after init: `FreeType (2.15.0; 2.15.0)`) |

A mismatch aborts the run, so a silent fallback to the core default cannot pass.

Consequence: baselines are **per font module**. A difference between the two baselines is
expected; a difference within one baseline is a defect.

## 4. Canonicalization

Per frame, the harness serializes:

- texture list: count, then per texture `Status`, `Format`, `Width`, `Height`, `BytesPerPixel`,
  presence flag and the **pixel bytes** when present;
- number of `ImDrawList`s;
- per list: vertex and index buffer sizes, command count;
- vertices: `pos.x`, `pos.y`, `uv.x`, `uv.y`, `col` in buffer order;
- index buffer;
- commands: `ElemCount`, `ClipRect`, `VtxOffset`, `IdxOffset`, presence of a user callback, and
  the **texture slot index**.

Then SHA-256 over the frame stream, plus an aggregate hash.

Two deliberate decisions:

- **Pixel payloads are hashed** — that is where font modules differ; geometry alone cannot see it.
- **Raw `ImTextureID` is not hashed** — it is a pointer, unstable across runs, and
  `ImDrawCmd::GetTexID()` asserts before the renderer has uploaded the texture. The stable texture
  slot index is hashed instead.

## 5. Comparison levels

| Level | Applies to | Criterion |
|---|---|---|
| **strict** | same test binary, repeated runs | hashes byte-identical |
| **strict** | same toolchain, different variants | hashes byte-identical; gates variant parity (ADR 0002) |
| **tolerant** | across compilers/platforms | structure identical; coordinates within epsilon |

Measured result so far: gcc 16.2 and clang 23.1 produce **identical** hashes for both font modules,
so the strict level currently holds across these two compilers as well.

## 6. Scripted input

The sequence injects, deterministically: mouse movement every frame, a click (frames 10/14),
a key press (frames 40/42) and text input (frame 60). Every event goes through
`io.AddMousePosEvent` / `AddKeyEvent` / `AddInputCharactersUTF8`, never through the OS.

## 7. Test matrix

| Test | Scope | Gate |
|---|---|---|
| `abi_*` | all loaded modules report the same ABI hash | every commit |
| `module_identities` | ids are unique, the build fingerprint is filled, every declared range accepts the Dear ImGui in use, `open_by_id` finds a module by id (V4) | every commit |
| `header_contract` | the public headers compile at C++11 and the ABI structs keep their layout | every commit |
| `vendor_integrity` | `third_party/**` is byte-identical to `vendor.lock` | every commit (vendored mode) |
| `tunnel_parity`, `tunnel_custom` | the tunnelled UI hashes identically to direct calls | every commit |
| `demo_display_*_smoke` | glfw+gl3, win32+dx11 and glfw+vulkan create a window and present frames | every commit; Vulkan skips without a device |
| `compat` | the sources build and pass their structural tests against older Dear ImGui tags | before widening a range (doc/14) |
| `isolated_plugin` | an isolated plugin (no ImGui header, no host imports) loads, refuses a host without its texture format, and hashes identically to the host's own drawing | every commit |
| `isolated_plugin_no_host_imports` | the plugin's import table names no host, distimgui or imgui library | every commit |
| `isolated_renderer` | the C frame mirror handed to an isolated renderer digests identically to ImDrawData, texture pixels included | every commit |
| `isolated_renderer_no_host_imports` | the renderer plugin's import table names no host library | every commit |
| `isolated_renderer_gl3` | the isolated GL3 renderer plugin draws the same framebuffer as the in-tree GL3 renderer (`59e7389a`, hidden GLFW window) | every commit |
| `isolated_renderer_gl3_no_host_imports` | the GL3 plugin's import table names no host library | every commit |
| `isolated_display_glfw_gl3` | an isolated display plugin (window + input + GL3 renderer) drives the frame protocol in a host that links neither GLFW nor OpenGL | every commit |
| `isolated_display_glfw_gl3_no_host_imports` | the display plugin's import table names no host library | every commit |
| `broker_gauge` | the gauge plugin runs in a separate broker process and draws the same pixels as the host's own gauge (`0a61aa8b`) | every commit (Windows) |
| `broker_display` | an isolated display plugin runs in the broker process; the host (no GLFW/OpenGL link) gets input and presents frames through shared memory; after the broker is killed and restarted the fresh renderer receives every texture again | every commit (Windows) |
| `host_services_v5` | input snapshot (`io_get_state`), clipboard round-trip, `draw_mesh` appending a textured quad, and the UI tunnel table (version 4) attached at services version 5 (added for the out-of-tree widget plugins) | every commit |
| `broker_crash` | killing the broker makes the pending call return `DISTIMGUI_BROKER_STATUS_DEAD` at once; restart brings up a fresh process that draws the same gauge; an in/out integer argument is written back | every commit (Windows) |
| `broker_helper` | the optional C++ broker helper (`include/sdk/distimgui_broker_client.hpp`) drives `Gauge` and `Bump` through `Session`/`Call` (value, in/out and C++20 `std::span` arguments), reports unknown functions and invalid calls as statuses, restarts the broker and stops it via RAII; the same header also compiles as C++17 | every commit (Windows) |
| `golden_*` | strict hash vs baseline | every commit |
| `parity` | all variants of one toolchain produce identical hashes | from S6 |
| `negative` | wrong ABI hash → refusal with a clear error | loaders (V2, V4, V5) |
| `heap` | 10 000 frames + 100 create/destroy cycles, RSS flat | S6 |
| `docking` | dock nodes, layout persistence between frames | S6 |
| `hot-reload` | module reload preserves or cleanly resets state | V2, V4 |
| `gpu-smoke` | gl3/dx11 render 300 demo frames, no validation errors | local/nightly |
| `interactive` | human passes all demo sections | before releasing a variant |

Implemented today: `abi_stb`, `abi_freetype`, `golden_stb`, `golden_freetype` (CTest).

## 8. Baseline management

- Baselines live in `tests/golden/<font-module>/frames.sha256`, small text files, committed.
- Updating requires the explicit `--update-golden` flag.
- A baseline change must be visible in the commit diff and justified in the commit message.
- Silent baseline replacement is a protocol violation, not a shortcut.

## 9. Acceptance criteria per variant

1. `abi_*` and `golden_*` pass for both font modules;
2. `parity` against the reference variant of the same toolchain passes;
3. `ldd`/`ntldd` shows a single shared CRT;
4. the internal-export check from `02-abi-contract.md` §12 passes (for DLL variants);
5. `interactive` demo pass is recorded in the stage notes.

## 10. Upstream interactions discovered

Recorded because each one cost time and will recur on the next variant:

| Symptom | Cause | Handling |
|---|---|---|
| `ImDrawCmd::GetTexID()` asserts before first render | 1.92+ texture system: the ID is assigned by the backend on upload | hash `TexRef`/slot index, never `GetTexID()` in the harness |
| `AddFontDefault()` asserts with a custom loader | `imgui.cpp:11914` vector-font heuristic changed between load and init | do not use the built-in font in the harness |
| Two font modules produce identical output | demand-driven atlas + pixel font | scalable default face + loader-name assertion |

## 11. Not a test

A program that "starts and shows something", a screenshot alone, a successful link, or a passing
compile is not acceptance evidence.
