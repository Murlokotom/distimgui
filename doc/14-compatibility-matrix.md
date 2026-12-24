# 14. Compatibility matrix

The declared range is `IMGUI_VERSION_NUM 19210 .. 19399` (Dear ImGui **1.92.1 … 1.93.x** docking).
This document records the evidence and the two versions that are deliberately outside it.

Tooling: [ADR 0013](decisions/0013-module-identity-and-compatibility.md),
[ADR 0014](decisions/0014-vendor-modes-and-integrity.md).

## 1. Why a range at all

A binary is tied to one Dear ImGui build (the context layout is not stable); the range describes what
the *sources* support, and is enforced when they are compiled. The matrix builds the project against
each tag and runs the structural tests, so the range is a measured claim rather than a hope.

## 2. How to reproduce

```bash
cmake -DSOURCE_DIR=<repo> \
      -DBUILD_ROOT=<repo>/build/compat-matrix \
      -DCXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe \
      -P tools/verify_compat.cmake
```

For every tag in `cmake/compat_pins.cmake` the script downloads the archive (sha256-checked),
configures with `DISTIMGUI_VENDOR_MODE=external`, builds and runs CTest with `-E golden`.

The golden test is excluded on purpose: its baselines belong to the pinned tag, and another Dear
ImGui legitimately draws a different demo. Everything else runs: `abi_*`, `module_identities`,
`header_contract`, `tunnel_parity`, `tunnel_custom`, `shared_crt`.

## 3. Results

Measured 2026-12-24, GCC 16.2.0, Debug, ImPlot and ImPlot3D built from the pinned vendored trees:

| Tag | `IMGUI_VERSION_NUM` | Build | Tests (golden excluded) | ABI hash |
|---|---|---|---|---|
| `v1.92.1-docking` (floor) | 19210 | ok | 7/7 | `0963a255…` |
| `v1.92.9b-docking` | 19291 | ok | 7/7 | `5b763cf6…` |
| `v1.93.1-docking` (pinned) | 19310 | ok | 12/12 incl. golden | `53068ab7…` |

The floor row is built with ImPlot and ImPlot3D included, so the plots modules are covered by the
range as well.

## 4. Near misses, and why

| Tag | Result | Reason |
|---|---|---|
| `v1.92.0-docking` | rejected at compile time | `ImFontAtlas::SetFontLoader()` does not exist yet (the field is `FontLoader`); the font modules need the accessor that appeared in 1.92.1 |
| `v1.91.9b-docking` | rejected at compile time | the whole 1.92 texture/font system is missing (`ImGuiBackendFlags_RendererHasTextures`, `ImFontLoader`, `SetFontLoader`) |

Both fail with the generated guard, not with an obscure error:

```
modules/imgui_core/imgui_core_compat.h:6:2: error: #error "distimgui.core supports Dear ImGui
IMGUI_VERSION_NUM 19210..19399; this build uses a different version"
```

A 1.91 build is therefore impossible by construction, which is the intended behaviour: better a clear
compile error than a build that links and corrupts the context at run time.

## 5. Widening the range

1. Add the tag to `cmake/compat_pins.cmake` (url + sha256).
2. Run `tools/verify_compat.cmake` until it passes.
3. Lower `DISTIMGUI_IMGUI_MIN` (or raise `MAX`) in `cmake/DistImguiModule.cmake`.
4. Update this table and the range in `doc/12-module-identity-and-compatibility.md`.
