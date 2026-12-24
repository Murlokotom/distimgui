# 0014. Third-party sources: one mode, one lock, no edits

Status: accepted; the default mode is superseded by [ADR 0017](0017-sources-are-downloaded.md)
Date: 2026-12-24

## Context

`DISTIMGUI_VENDOR_DIR` pointed at `third_party/imgui`; the ImPlot and ImPlot3D paths were hardcoded
in their `CMakeLists.txt`. A project that already had its own Dear ImGui checkout had to copy it in,
and nothing detected a local edit inside a vendored tree — including our own: the null backend lived
in `third_party/imgui/backends/imgui_impl_null.cpp` even though upstream has no such file, so the
"vendored copies are verbatim" claim was already false.

## Decision

### Three roots, three modes

`DISTIMGUI_IMGUI_DIR`, `DISTIMGUI_IMPLOT_DIR`, `DISTIMGUI_IMPLOT3D_DIR`, selected by
`DISTIMGUI_VENDOR_MODE`:

| Mode | Behaviour |
|---|---|
| `vendored` (default) | `third_party/**`, verified against `third_party/vendor.lock` |
| `external` | the caller points the roots at its own checkouts; version still enforced by the compat headers |
| `download` | the pinned archive of each library is fetched at *configure* time into `<build>/_vendor` |

`download` is opt-in because the project rule is "no network during a build". Configure is the only
place it happens, the archives are hashed (`cmake/vendor_pins.cmake`) and cached, so a second
configure is offline.

### The lock

`third_party/vendor.lock` lists the sha256 of every vendored file; `cmake/check_vendor.cmake` compares
the tree with it, in both directions: a modified file, a missing file *and an extra file* are errors.
`tools/update_vendor_lock.py` regenerates the lock after a deliberate update.

Measured: 41 files, `vendor_integrity` passes in 0.03 s.

### The null backend was ours

`imgui_impl_null.{h,cpp}` moved to `modules/imgui_renderer_null/`. With that move the vendored Dear
ImGui tree is byte-identical to `analysis/imgui` for every file it contains — verified file by file.
A module that upstream does not ship belongs to a module of ours, not to the vendored tree.

## Consequences

- `external` mode makes the compatibility matrix possible: build against the upstream tag 1.92.1
  without touching the repository.
- Downloading the pinned tag and building it produced the same ABI hash as the vendored copy
  (`53068ab7…`) and passed the full test suite, which is a direct check that `third_party` equals the
  pin.
- A future patch to a vendored file is visible as a `vendor_integrity` failure, which is the point.

## Alternatives

- **Git submodules.** Rejected: they pin a commit but do not detect a modified file, and they make a
  source archive of this project harder to produce.
- **System packages** (`libimgui-dev`). Rejected: Dear ImGui has no stable ABI and distributions pin
  arbitrary tags; the version must be part of the build identity.
- **Always download.** Rejected: offline builds are a requirement.
