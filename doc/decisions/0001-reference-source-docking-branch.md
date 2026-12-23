# 0001. Primary reference source is the docking branch tag

Status: accepted
Date: 2026-12-23

## Context

The build target needs docking and multi-viewport support, so the plain `master` sources are not
sufficient. At the same time, the reference tree is used for `file:line` citations throughout the
documentation, so a single unambiguous primary tree is required.

Measured difference between the two release tags (full table in `analysis/VERSIONS.md`):

| Fact | master `v1.93.1` | docking `v1.93.1-docking` |
|---|---|---|
| `IMGUI_VERSION` / `_NUM` | `"1.93.1"` / 19310 | `"1.93.1"` / 19310 |
| `ImGuiConfigFlags_DockingEnable` | 0 occurrences | 3 |
| `ImGuiConfigFlags_ViewportsEnable` | 0 occurrences | 4 |
| `struct ImGuiDockNode` | absent | present |
| differing files | — | 83 of 299 |
| `imgui.cpp` lines | 16 901 | 22 311 |
| `IMGUI_API` in `imgui.h` | 603 | 619 |
| `IMGUI_API` in `imgui_internal.h` | 518 | 563 |

The version number is identical, which makes the two builds indistinguishable by version alone.

## Decision

`analysis/imgui/` is **Dear ImGui `v1.93.1-docking`** (commit `144727fad6ded3055d388dadc4072c9c25ee1891`)
and is the only source tree used to build modules. The `master` tree is kept read-only as a
reference at `analysis/imgui-1.93.1-master/` (commit `1ddd7ee13d12cf2663ca175141e38398fab39711`).

Compatibility between modules is never decided by `IMGUI_VERSION_NUM`; it is decided by an ABI
hash computed over the header bytes.

## Consequences

- Every `file:line` reference in `doc/**` and `agents/**` points to the docking tree unless
  explicitly stated otherwise.
- The ABI hash must not be derived from `IMGUI_VERSION_NUM`, otherwise a master-built module would
  be accepted by a docking core and fail at runtime.
- Mixing modules built against master with a docking core is forbidden, including third-party
  add-ons (they must be rebuilt, not re-used as prebuilt binaries).
- `analysis/hello_imgui/external/imgui` is populated with the docking tree, while hello_imgui
  upstream targets master: hello_imgui is kept as a **reference implementation**, not as a
  supported build target. This limitation is documented in `analysis/VERSIONS.md`.
- Cost: two trees to keep in sync on every update (see `agents/sources.md` §4), about 7.9 MB extra.

## Alternatives

- **Only docking, delete master.** Rejected: the version number does not distinguish the branches,
  so without a reference tree it becomes impossible to tell whether an observed behaviour is
  upstream ImGui or docking-specific.
- **Only master.** Rejected: no docking and no multi-viewport support, which the project requires.
- **Git clones instead of tag archives.** Rejected: heavier trees, `.git` noise inside a read-only
  reference tree, and no benefit for reading code.
