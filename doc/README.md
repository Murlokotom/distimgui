# Documentation index

All product documentation is written in English. Internal agent rules are kept outside this
repository (`../agents/`).

Status legend: `planned` — scheduled, `draft` — being written, `review` — ready for review,
`accepted` — normative.

## Existing

| File | Topic | Status |
|---|---|---|
| [decisions/README.md](decisions/README.md) | Architecture Decision Records: rules and template | accepted |
| [06-modules/README.md](06-modules/README.md) | Functional modules list and per-module doc rules | accepted |

## Planned

| File | Topic | Stage |
|---|---|---|
| `00-overview.md` | Goals, terminology, scope, non-goals | S1 |
| `01-source-map.md` | Source file → module map, measured coupling | S1 |
| `02-abi-contract.md` | Normative module boundary contract | S1 |
| `09-roadmap.md` | Stages and exit criteria | S1 |
| `05-build-system.md` | CMake layout, presets, install/export | S2 |
| `07-testing.md` | Test matrix, acceptance criteria | S2 |
| `08-risks.md` | Risk register | S2 |
| `03-facade.md` | C-ABI facade generator (V2 only) | S5 |
| `04-variants/v1-monolithic-dll.md` | Monolithic DLL, static linkage | S4 |
| `04-variants/v2-monolithic-dll-dlopen.md` | Monolithic DLL, manual load | S5 |
| `04-variants/v3-monolithic-static.md` | Monolithic static library | S2 |
| `04-variants/v4-modules-dynamic-core.md` | Per-module DLLs, dynamic core | S6 |
| `04-variants/v5-modules-static-core.md` | Per-module DLLs, static core | S6 |
| `04-variants/v6-hybrid-renderer-plugins.md` | Static runtime, renderer plugins | S6 |
| `04-variants/v7-compile-time-profiles.md` | Feature-flagged single library | S6 |

## Roadmap summary

- **S0** — done: reference sources pinned to `v1.93.1-docking`, master kept as reference
  ([ADR 0001](decisions/0001-reference-source-docking-branch.md)).
- **S1** — overview, source map, ABI contract.
- **S2** — CMake skeleton + V3 static baseline.
- **S3** — spike: internal symbol export across a real DLL boundary.
- **S4** — V1 monolithic DLL.
- **S5** — facade generator + V2 manual load.
- **S6** — V4, V5, V6, V7 and per-module external libraries.
- **S7** — packaging, full test matrix, documentation finalization.
