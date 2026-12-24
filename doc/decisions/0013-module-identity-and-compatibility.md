# 0013. Modules carry a stable identity and declare what they support

Status: accepted
Date: 2026-12-24

## Context

Until now every module reported `{name, version, abi_hash}`. All three were nearly useless for
support:

- `version` was `PROJECT_VERSION` for every module, so it identified the project, not the module;
- `abi_hash` is a hash of the Dear ImGui headers and therefore identical for all modules of a build;
- `name` was the CMake target name, which changes with the composition (`imgui_widgets` is a static
  archive in V3, part of `dist_imgui` in V1, and `imgui_runtime` in V4).

Nothing recorded the build standard, the compiler, or which Dear ImGui version a binary was built
against. And the only compatibility rule was "the hash must be equal", which is correct but says
nothing about which versions the *sources* support.

## Decision

### Two questions, two kinds of data

| Field | Question | Checked |
|---|---|---|
| `built_imgui_version`, `abi_hash`, `build_flags`, `cxx_standard`, `compiler` | what exactly is this binary? | always, hard |
| `compat[]` | which versions may this source be built against? | at compile time, and optionally at load time |

Dear ImGui's `ImGuiContext` layout is not stable, so a binary is compatible with exactly one Dear
ImGui build. A range cannot make an old binary run against a new context, and this project does not
pretend otherwise (the C-ABI isolation of contexts is a separate, future design). The range answers a
different, useful question: "can I rebuild this module against 1.92?" — and the matrix in
`tools/verify_compat.cmake` proves the answer by building it.

### Identity

`distimgui_module_info` (v2) carries `struct_size`, `module_id` (reverse-DNS, e.g.
`distimgui.renderer.gl3`), `display_name`, `module_version`, `builder`, `abi_hash`, `abi_version`,
`built_imgui_version`, `build_flags`, `cxx_standard`, `compiler`, `compat[]` and `capabilities[]`
(`renderer.api=opengl3`, `fonts.rasterizer=stb`, `window.system=glfw`).

Every shared module exports the identity under one fixed symbol, `distimgui_module_identity()`, so the
loader can read it without knowing the file or target name. Static modules export
`distimgui_info_<name>()`, and the generated `dist_imgui_manifest` lists them for the application.

The loader gained `distimgui_loader_open_by_id(directory, module_id)`: it walks the shared libraries of
a directory and returns the one whose identity matches. File names stop being part of the contract.

### Compatibility

A module declares `COMPAT` entries: `dependency:min:max:api_min:api_max:requires:forbids`, where
features are `docking`, `viewports`, `obsolete_api`, `demo`, `freetype`. `distimgui_add_module`
generates a header that turns a violation into `#error`, so a wrong Dear ImGui cannot even be
compiled, in any composition. The same data is exposed at run time for the loader.

Three loader policies exist:

- `exact` (default) — hash equality, as before;
- `range` — the module's declared range and features must accept the host; weaker, for experiments;
- `any` — no checks, debugging only.

`DISTIMGUI_COMPAT_POLICY` selects one at start-up (`exact` when unset).

## Consequences

- The identity test (`module_identities`) checks uniqueness, the hash, the build standard, and that
  every module's declared range accepts the Dear ImGui it was built with — in every composition.
- Two modules claiming the same id are a test failure, not a surprise at run time.
- Adding a module means choosing an id and a range; both are visible in one place.
- The ABI contract revision moved to 2, and CMake now reads it from the public header instead of
  keeping a duplicate variable.
- `distimgui_compat_check()` and the version helpers are provided by `dist_imgui_abi` in *every*
  image, so the facade generator must not forward them (it now skips them explicitly).

## Alternatives

- **A single "compatibility hash"** that changes only on breaking changes. Rejected: it cannot express
  "worked with 1.92, breaks with 1.94" and it silently accepts untested combinations.
- **UUID per build.** Rejected: it identifies a build, not a module; support needs a stable name.
- **Runtime range as the default.** Rejected: it turns a guaranteed failure (hash mismatch) into a
  crash inside Dear ImGui when the layout happens to differ.
