# 0017. Sources are downloaded, not committed

Status: accepted
Date: 2026-12-24

Supersedes [ADR 0014](0014-vendor-modes-and-integrity.md) in one point: which mode is the default.

## Context

The repository carried `third_party/imgui`, `third_party/implot` and `third_party/implot3d` — about
40 files of upstream code, one commit each time upstream was updated, and no way to tell a "pinned
copy" from "someone fixed a typo here" without the lock file. A public repository that vendors
Dear ImGui this way also duplicates work that `FetchContent`, submodules and package managers exist
for.

ADR 0014 introduced `vendored | external | download` and made `vendored` the default. That default
assumes the trees are part of the repository.

## Decision

The three trees are **removed from git**. The default is `DISTIMGUI_VENDOR_MODE=download`:

```bash
cmake --preset mingw-debug      # fetches the pinned archives at configure time
```

- The archives are pinned by URL and sha256 in `cmake/vendor_pins.cmake`; a mismatch aborts the
  configure before anything is extracted.
- Downloads are cached in `DISTIMGUI_VENDOR_CACHE` (default `<build>/_vendor`), so a second configure
  is offline and CI can share one download between its build trees.
- `external` remains for people who keep their own checkout (a submodule, a shared SDK).
- `vendored` remains for source archives that ship with the trees in place; it now fails with an
  explicit message when `third_party/imgui/imgui.h` is absent.

The remaining `third_party/` content is ours (`fonts/`) and is verified by
`third_party/vendor.lock` (2 files) and `vendor_integrity`.

## Consequences

- A fresh clone needs network **once** at configure. This is the trade the project chooses: the
  repository holds no third-party source, and the build says exactly what it downloads.
- `tools/run_ci.cmake`, `tools/build_v5.cmake` and `tools/build_variants.cmake` set a shared cache, so
  the eleven build trees of a full CI run download once.
- The compatibility matrix (`tools/verify_compat.cmake`) already downloaded its tags; it now shares
  the same cache.
- `git clone` is smaller by ~40 files, and upstream updates become a one-line change in
  `cmake/vendor_pins.cmake` plus a new lock entry, not a bulk commit.
- The ABI hash still hashes the *headers actually used*, so a download mismatch is caught twice: by
  the archive hash and by the ABI hash the modules report.

## Alternatives

- **Git submodules.** Rejected: a submodule still pins a commit, adds a second checkout step, and
  cannot be built from a source archive.
- **`FetchContent`.** Considered; it would work, but the project needs only three file sets and no
  CMake targets from upstream, so a plain archive download with a hash is simpler and works without
  git installed.
- **Keep the trees.** Rejected by the maintainer: the repository should not mirror upstream.
