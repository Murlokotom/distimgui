# 02. ABI contract

Status: draft (normative once accepted)
Stage: S1

This document is the single normative source for module boundaries. If code contradicts it,
the code is wrong. Changes require an ADR in `decisions/`.

## 1. Scope

Applies to every module and every composition variant (V1..V7). Defines:

- which state may exist in which module;
- how symbols cross a boundary;
- what a loader must verify before using a module;
- what is forbidden.

## 2. Rule 1 — single owner of `imgui.cpp`

`imgui.cpp` is compiled into **exactly one module of the process**: `imgui_core`.

Evidence:

| Fact | Location |
|---|---|
| current context pointer | `imgui.cpp:1572` — `ImGuiContext* GImGui = NULL;` |
| allocator statics | `imgui.cpp:1585` — `static ImGuiMemAllocFunc GImAllocatorAllocFunc = MallocWrapper;` |
| upstream warning | `imgui.h:403`, `imgui.cpp:1522` — "Heaps and globals are not shared across DLL boundaries!" |

A second compilation of `imgui.cpp` creates a second `GImGui`, a second set of allocators and,
in practice, a second context. Symptoms are not a crash at load but corrupted UI state later.

**Therefore:** `imgui_widgets`, `imgui_ext_*`, renderers and platform backends never compile
`imgui.cpp`, `imgui_draw.cpp` or `imgui_tables.cpp`.

## 3. Global state inventory

| Symbol | Kind | Owner | Crosses boundary? |
|---|---|---|---|
| `GImGui` | exported variable, `imgui_internal.h:235` | core | **yes**, read/write by internal consumers |
| `GImAllocatorAllocFunc` / `FreeFunc` / `UserData` | file-static, `imgui.cpp:1585` | core | no — accessed only through `ImGui::MemAlloc`/`MemFree` |
| `ImGuiContext` instance | heap object | core | by pointer only |
| `ImFontAtlas` instance | owned by context | core | by pointer only |
| everything else | fields of `ImGuiContext` | core | by pointer only |

There is exactly **one** exported variable in the whole public and internal API surface. This is
what makes the export strategy in §4 viable without patching the headers.

Practical consequence: because only core owns the allocators, `SetAllocatorFunctions()` is called
**once** by the host at startup, not once per module boundary. The upstream advice to call
`SetCurrentContext()` + `SetAllocatorFunctions()` "for each boundary" describes a design where
`imgui.cpp` is duplicated — this contract forbids that design.

## 4. Symbol export and import

Dear ImGui's `IMGUI_API` **stays empty**. No `__declspec(dllexport)`, no `__declspec(dllimport)`,
no header forking.

| Platform | Mechanism | Flags |
|---|---|---|
| Windows / MinGW | export everything, import via auto-import | `-Wl,--export-all-symbols`, `-Wl,--enable-runtime-pseudo-reloc` |
| Linux / ELF | default visibility | no `-fvisibility=hidden`; no `--exclude-libs` |

Verified on MinGW (S3, ADR 0005):

- `imgui_runtime.dll` exports `GImGui` and the whole public/internal surface;
- consuming executables import `ImGui::CreateContext` and call it through an auto-import thunk
  (`jmp *__imp__...`), and contain **no** copy of the core (`DockContextBuildNodesFromSettings`
  is absent from the shared executable but present in the static one);
- data import works across a DLL→DLL boundary: an isolated two-DLL experiment confirmed that a
  consumer DLL writes a variable owned by another DLL (`result=2`);
- a shared build passes the **same** golden baselines as the static build, byte for byte.

Consequence for packaging: `imgui_core` and `imgui_widgets` cannot be separate DLLs (ADR 0005).
In shared variants they form `imgui_runtime`; every other module keeps a one-way dependency on it
and remains a separate binary.

Rationale: MSVC is out of scope, so the dual-macro problem (`dllimport` on declarations that are
also definitions in the same translation unit) does not have to be solved by patching upstream
headers. Patching headers would turn every upstream update into a merge exercise.

`GImGui` is imported as data. If auto-import of data proves unreliable on a given toolchain, the
approved fallback is a glue translation unit per module: the module defines its own `GImGui`
pointer and receives it from the loader through an exported setter. The fallback must be recorded
in an ADR and applied uniformly, never per module.

## 5. CRT and heap

All modules that exchange objects share **one CRT and one heap**:

- shared UCRT (`ucrtbase.dll`), shared `libstdc++-6.dll`, shared `libgcc_s_seh-1.dll`;
- forbidden: `-static`, `-static-libgcc`, `-static-libstdc++`, static CRT linkage inside a module.

Objects allocated by one module are freed through the API of the owning module. The host never
calls `free()`/`delete` on memory returned by imgui, and modules never free host memory.

Verification is part of the test gate:

```bash
ntldd -R build/<preset>/imgui_widgets.dll     # Windows
ldd build/<preset>/libimgui_widgets.so        # Linux
```

## 6. Layout lockstep

Every module is compiled against **byte-identical** copies of `imgui.h`, `imgui_internal.h` and
`imconfig.h`. There is no compatibility layer for older layouts.

Consequences:

- `ImGuiContext`, `ImGuiWindow`, `ImGuiDockNode`, `ImDrawList`, `ImFont`, `ImFontAtlas` layouts match
  across modules by construction;
- inline functions from `imgui_internal.h` are compiled into each module and operate on the same
  layout;
- a struct added or reordered upstream is an ABI break that forces a rebuild of all modules.

## 7. ABI hash

Every module exports:

```c
uint32_t    distimgui_abi_version(void);      /* contract revision, bump on contract change */
const char* distimgui_abi_hash(void);         /* 64 lowercase hex chars, SHA-256 */
```

The hash is computed over, in this exact order:

1. raw bytes of `imgui.h`;
2. raw bytes of `imconfig.h`;
3. raw bytes of `imgui_internal.h`;
4. the sorted list of `NAME=VALUE` build-profile macros (all `IMGUI_DISABLE_*`, `IMGUI_ENABLE_*`,
   `IMGUI_USE_*`, `IMGUI_DEFINE_MATH_OPERATORS`, `IMGUI_HAS_DOCK` if defined);
5. pointer size and endianness;
6. C++ ABI identifier (`itanium` / `msvc`) and target triple.

The hash **excludes** the module name and module version: it describes the shared contract, not
the artifact identity.

The hash **must not** be derived from `IMGUI_VERSION_NUM`: master and docking 1.93.1 both report
`19310` while differing in 83 files (ADR 0001).

Loader behaviour on mismatch: refuse to load, report both hashes through
`distimgui_last_error()`, never continue in "best effort" mode.

## 8. Initialization sequence

| # | Step | Who |
|---|---|---|
| 1 | resolve/load modules, verify every ABI hash | loader / host |
| 2 | `ImGui::CreateContext()` | core |
| 3 | `ImGui::SetAllocatorFunctions()` (optional) | host, once |
| 4 | `ImGui::GetIO()` configuration (`ConfigFlags`, `DeltaTime`, ini path or `IniFilename = NULL`) | host |
| 5 | platform backend `Init` | platform module |
| 6 | renderer backend `Init` | renderer module |
| 7 | fonts: atlas config and build | `imgui_fonts` |
| 8 | frame loop: platform `NewFrame` → `ImGui::NewFrame` → UI → `ImGui::Render` → renderer `RenderDrawData` | host |
| 9 | shutdown in reverse order; `ImGui::DestroyContext()` last | host |

Rule: no module may call `ImGui::CreateContext()` except core, and no module may cache
`ImGuiContext*` across frames — the pointer is read through `GImGui`/`GetCurrentContext()`.

## 9. Docking is part of the ABI

`ImGuiConfigFlags_DockingEnable`, `ImGuiConfigFlags_ViewportsEnable` and `ImGuiDockNode` change the
layout of `ImGuiContext` and `ImGuiWindow`. A module built against master `1.93.1` is therefore
incompatible with a docking core even though the version number matches.

Multi-viewport (`ViewportsEnable`) additionally requires the platform module to handle multiple
OS windows; a platform module that was built without that support must reject the flag rather than
silently ignore it.

## 10. Error handling

- The C ABI is `noexcept`; no C++ exception crosses a module boundary.
- Every fallible entry point returns a status; no `abort()` on recoverable conditions.
- `distimgui_last_error()` returns a thread-local, human-readable string owned by the module that
  produced it.
- A missing module, a hash mismatch, or a missing required symbol is a **hard failure**.

## 10.1 Widget tunnel ABI

The tunnel (ADR 0012, [11-widget-tunnel.md](11-widget-tunnel.md)) is a second, name-addressed entry
point into a module. Its ABI is `distimgui_arg`/`distimgui_tunnel_entry` from
`include/tunnel/distimgui_tunnel.h`:

- no Dear ImGui type appears in it; `VEC2` is `float[2]`, `BUF` is `char*` plus a capacity;
- a slot is `{kind, count, value, capacity}`; `value` is caller-owned storage, so the same slot is
  input and output;
- `distimgui_tunnel_entry` carries `{name, min_args, max_args, returns, kinds, adapter}`; the adapter
  returns a `DISTIMGUI_CALL_*` status and writes the widget result to `int* result`;
- both structures are plain C aggregates with fixed-width fields; adding a kind is an ABI change and
  requires bumping `DISTIMGUI_ABI_VERSION`;
- an adapter must validate the whole argument list before it calls anything, so a rejected overload
  has no side effects.

## 11. Forbidden

1. Compiling `imgui.cpp`/`imgui_draw.cpp`/`imgui_tables.cpp` into more than one module.
2. `IMGUI_API` redefined to `dllexport`/`dllimport`; forking the upstream headers.
3. Static CRT or static `libstdc++` in a module that shares objects.
4. Freeing imgui-allocated memory in the host or in another module.
5. Using `IMGUI_VERSION_NUM` as a compatibility check.
6. Mixing master-built and docking-built modules.
7. Host code calling the internal API (`imgui_internal.h`) — internal export exists only for
   sibling modules (`imgui_widgets`, `imgui_ext_*`), and is not a public contract.
8. Passing `std::string`, `std::vector` or any type with a non-trivial destructor across a
   boundary.
9. Silent continuation after a hash mismatch.

## 12. Verification checklist

Run before accepting any new module or variant:

```bash
# exported internal symbols reachable
nm -D --defined-only build/<preset>/libimgui_widgets.so | grep -c 'ImGui'
nm -D --defined-only build/<preset>/libimgui_core.so    | grep 'GImGui'

# no duplicate core
nm -D --defined-only build/<preset>/libimgui_widgets.so | grep -E 'CreateContext|DestroyContext'   # must be empty

# single shared CRT
ldd build/<preset>/libimgui_widgets.so | grep -E 'libstdc\+\+|libgcc|ucrt'

# ABI hashes agree across all modules
build/<preset>/dist_imgui_test_host --check-abi
```

`--check-abi` prints the hash of every loaded module and fails on any difference.
