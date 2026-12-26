# 0017. Third-party sources are supplied or downloaded and pinned

- Status: accepted (updated for `IMGUI_DIR`/`IMPLOT_DIR`/`IMPLOT3D_DIR`/`CACHE_DIR`)

## Decision

Third-party sources are never committed. `IMGUI_DIR`, `IMPLOT_DIR` and `IMPLOT3D_DIR` may point
directly at source directories; otherwise the pinned archives from `cmake/vendor_pins.cmake` are
downloaded into `CACHE_DIR` (default `<build>/_vendor`) and verified by SHA-256. Required files and
the Dear ImGui version (`>= 1.93.1`) are validated at configure time. Installed headers are
accompanied by upstream license files and a `VENDOR.md` manifest.
