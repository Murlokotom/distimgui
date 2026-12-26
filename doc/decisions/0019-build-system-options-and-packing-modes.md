# 0019. Orthogonal build options and packing modes

- Status: accepted

## Context

The previous fixed variant set duplicated build logic and made combinations hard to reason about.

## Decision

Replace fixed variants with orthogonal options:

- packing: `SINGLE_STATIC`, `SINGLE_SHARED` (default), `SEPARATED_SHARED`; highest enabled wins;
  all off is an error;
- optional libraries: `INCLUDE_IMPLOT`, `INCLUDE_IMPLOT3D` (merged in single modes, separate DLLs in
  `SEPARATED_SHARED`);
- backend selection: canonical `BACKEND` names; `BACKEND_PLUGIN` for non-isolated backend DLLs;
- fonts: `FONT_PLUGIN` for non-isolated font façade DLLs; otherwise in the runtime or separate DLLs;
- `IPLUGIN_SUPPORT` for isolated-plugin infrastructure (independent of packing);
- `EXAMPLE`, source directories, `CACHE_DIR`, C++ standard, test/install toggles.

`SEPARATED_SHARED` keeps core+widgets together (ADR 0005), compiles the demo into the runtime and
keeps host-side plugin services static. Old variants, presets, docs and tests are removed.

Build directories are hashed from the normalized configuration by `tools/configure.py` into
`Build<16 hex>`.
