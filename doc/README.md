# Documentation index

All product documentation is written in English. Internal agent rules are kept outside this
repository (`../agents/`).

Status legend: `planned` — scheduled, `draft` — being written, `review` — ready for review,
`accepted` — normative.

## Existing

| File | Topic | Status |
|---|---|---|
| [00-overview.md](00-overview.md) | Goals, terminology, scope, constraints, deliverables | draft (S1) |
| [01-source-map.md](01-source-map.md) | Source file → module map, measured coupling, separability verdicts | draft (S1) |
| [02-abi-contract.md](02-abi-contract.md) | **Normative** module boundary contract | draft (S1) |
| [05-build-system.md](05-build-system.md) | Build system, presets, module registration, ABI hash | draft (S2) |
| [07-testing.md](07-testing.md) | Golden demo as the primary gate, matrix, acceptance criteria | draft (S2) |
| [09-roadmap.md](09-roadmap.md) | Stages, deliverables, exit criteria | draft (S7) |
| [08-risks.md](08-risks.md) | Risk register | draft (S7) |
| [10-build-variants-guide.md](10-build-variants-guide.md) | **Practical guide**: flags, presets, artifacts, consumer recipes, troubleshooting | draft (S7) |
| [04-variants/v1-monolithic-dll.md](04-variants/v1-monolithic-dll.md) | Monolithic DLL + import library (implemented) | draft (S4) |
| [04-variants/v2-monolithic-dll-dlopen.md](04-variants/v2-monolithic-dll-dlopen.md) | Monolithic DLL loaded at run time via the generated facade (implemented) | draft (S5) |
| [04-variants/v4-modules-dll.md](04-variants/v4-modules-dll.md) | Per-module DLLs with a dynamic runtime (implemented) | draft (S6) |
| [04-variants/v5-static-runtime-plugins.md](04-variants/v5-static-runtime-plugins.md) | Static runtime in the executable, plugins in DLLs (implemented) | draft (S6) |
| [04-variants/v6-hybrid-renderer-plugins.md](04-variants/v6-hybrid-renderer-plugins.md) | Static runtime and periphery, renderers as plugins (implemented) | draft (S6) |
| [04-variants/v7-compile-time-profiles.md](04-variants/v7-compile-time-profiles.md) | Compile-time profiles (implemented) | draft (S6) |
| [03-facade.md](03-facade.md) | Dynamic facade generator: forwarders, table, coverage, limits | draft (S5) |
| [11-widget-tunnel.md](11-widget-tunnel.md) | Widget call tunnel: slots, defaults, reflection, coverage | draft (S8) |
| [12-module-identity-and-compatibility.md](12-module-identity-and-compatibility.md) | Module ids, build fingerprint, declared ranges, loader policies | draft (S10) |
| [13-cpp-standards.md](13-cpp-standards.md) | C++11 contract floor, C++20 default, measured matrix | draft (S10) |
| [14-compatibility-matrix.md](14-compatibility-matrix.md) | Dear ImGui versions the sources are proven against | draft (S10) |
| [15-installation.md](15-installation.md) | Five ways to install and consume distimgui, plus the module template | draft (S11) |
| [16-plugin-isolation.md](16-plugin-isolation.md) | Isolated plugins: host services, textures, capabilities, JSON manifest, C++ SDK | draft (0.2) |
| [04-variants/v3-monolithic-static.md](04-variants/v3-monolithic-static.md) | Monolithic static archives (implemented) | draft (S2) |
| [06-modules/](06-modules/) | One file per functional module | draft (S2) |
| [decisions/README.md](decisions/README.md) | Architecture Decision Records: rules and template | accepted |
| [06-modules/README.md](06-modules/README.md) | Functional modules list and per-module doc rules | accepted |

## Planned

| File | Topic | Stage |
|---|---|---|

## Decisions

| ADR | Title |
|---|---|
| [0001](decisions/0001-reference-source-docking-branch.md) | Primary reference source is the docking branch tag |
| [0002](decisions/0002-demo-as-conformance-test.md) | `imgui_demo` is the primary conformance test |

## Roadmap summary

- **S0** — done: reference sources pinned to `v1.93.1-docking`, master kept as reference.
- **S1** — done: overview, source map, ABI contract, testing strategy, roadmap.
- **S2** — done: CMake skeleton, V3 static baseline, golden demo harness (both font modules).
- **S3** — done: shared `imgui_runtime.dll`; auto-import mechanism validated; core↔widgets DLL split
  refused (ADR 0005), golden parity byte-identical.
- **S4** — done: V1 monolithic `libdist_imgui.dll` + import library, both font flavours.
- **S5** — done: generated facade (616 forwarders) and V2 run-time loading with ABI refusal.
- **S6** — done: V4 module DLLs, V5 plugins, V6 hybrid, V7 compile-time profile; ImPlot and
  ImPlot3D are modules.
- **S7** — done: CMake package + CPack, local CI with cross-variant parity, shared-CRT test,
  practical build guide.
