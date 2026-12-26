# 0005. imgui_core and imgui_widgets cannot be separate shared libraries

Status: accepted (S3 spike result, negative on the original premise)
Date: 2026-12-24

## Context

The requested module map had `imgui_widgets` as a **separate DLL** importing the internal API from
`imgui_core.dll`. The spike had to prove this before the separated shared packing was defined.

What the spike measured on `v1.93.1-docking`:

| Direction | Symbols | Examples |
|---|---|---|
| core → widgets | **70** | `ImGui::Button`, `ImGui::Scrollbar`, `ImGui::InputTextWithHint`, `ImGui::ButtonBehavior`, `ImGuiTabBar::ImGuiTabBar()`, `ImGuiTabBar::~ImGuiTabBar()`, `ImGuiInputTextState::ImGuiInputTextState()` |
| widgets → core | **237** | `ImItemAdd` helpers, `ImFormatString`, `ImTextCharToUtf8`, ... |

Building `imgui_core` as a shared library fails immediately with undefined references to exactly
those 70 symbols. The coupling is not just function calls: **object constructors and destructors
cross the boundary**, so lifetime ownership (`ImGuiInputTextState`, `ImGuiTabBar`) is shared.

PE has no lazy symbol binding. Options for a hard core↔widgets DLL split would be:

1. a generated **trampoline layer** for 70 symbols (including ctors/dtors — and a trampoline for a
   destructor is semantically wrong: the owning module would destroy an object it cannot see);
2. a **source fork** splitting `imgui_widgets.cpp` into "called by core" and "the rest" — a
   maintained fork of 10 000 lines that breaks on every upstream update;
3. **ELF-only** tolerance (`--allow-shlib-undefined` + `RTLD_GLOBAL`) — diverges per OS, and the
   platform matrix is Windows-first.

## Decision

1. In shared variants, `imgui_core` and `imgui_widgets` are packaged into **one** shared library,
   `imgui_runtime`. They remain part of the single runtime in single packing modes, where the linker resolves the
   cycle.
2. Every other module — `imgui_fonts_*`, `imgui_renderer_*`, `imgui_platform_*`, `imgui_ext_implot*`,
   `imgui_demo` — stays a genuinely separate binary. All of their dependencies on the runtime are
   **one-way**, which is exactly what makes them separable.
3. The export mechanism is confirmed and unchanged: `-Wl,--export-all-symbols` on MinGW,
   auto-import on the consumer side, `IMGUI_API` left empty.

## Consequences

- The original "widgets as a separate DLL" requirement is refused as unimplementable. The nearest
  honest equivalent is one runtime DLL that contains both.
- `SEPARATED_SHARED` ships `imgui_runtime` in place of a separate core/widgets pair.
  The sub-module structure is preserved at the *build* level (two CMake projects, two archives in
  single packing modes), just not at the *binary* level.
- No trampoline layer is maintained, so no new generation surface and no new ABI hazard.
- The static variant loses nothing: it still builds core and widgets independently.
- Third-party add-ons remain separate DLLs even though they use the internal API, because they only
  call into the runtime and never get called back (`implot`: `GImGui` ×21, `ImRect` ×100, all
  one-way).

## Evidence

| Check | Result |
|---|---|
| `imgui_core` as SHARED | link error: 70 undefined references |
| symbol intersection (nm) | core→widgets 70, widgets→core 237 |
| data auto-import across DLLs (isolated 2-DLL experiment) | `result=2` — a consumer DLL wrote a variable owned by another DLL |
| `imgui_runtime.dll` + exe | builds; `GImGui` exported; exe imports `ImGui::CreateContext` |
| exe "definition" of `CreateContext` | `jmp *__imp__ZN5ImGui13CreateContext...` — an auto-import thunk, not a copy |
| duplicated core in exe | absent: `DockContextBuildNodesFromSettings` exists in the static exe, missing in the shared one |
| exe size | 6 133 401 → 1 814 252 bytes (core moved to a 4 603 827-byte DLL) |
| golden demo | 4/4 pass against the **same** static baselines — output is byte-identical |
| ABI hash | identical across runtime and all static modules (`924dfcdf...`) |

## Alternatives

- **Trampoline layer of 70 stubs.** Rejected: destructors cannot be trampolined without breaking
  ownership; the layer would need regeneration on every upstream change and would hide real
  lifetime bugs until they corrupt memory.
- **Fork `imgui_widgets.cpp`.** Rejected: a maintained fork of the largest widget file, exactly the
  maintenance burden the project exists to avoid.
- **Merge widgets into core source-wise** (one module with 4 cpp files). Rejected as unnecessary:
  the runtime DLL already contains both, while the two CMake projects keep independent builds and
  keep the static variant's separation.
- **ELF-only split.** Rejected as the primary design: Windows is the primary platform, and two
  different module semantics per OS would be worse than one honest limitation.
