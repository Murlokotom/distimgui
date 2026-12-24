# 0015. C++11 is the contract, C++20 is the default build

Status: accepted
Date: 2026-12-24

## Context

The project forced `cxx_std_20` on every target — including
`target_compile_features(... PUBLIC cxx_std_20)`, which propagates to consumers. A user who builds
their application with C++11 or C++17 therefore could not link the modules at all, even though
nothing in the public headers needs more than C++11: `dist/*.h` are C, and Dear ImGui itself requires
C++11.

## Decision

- `DISTIMGUI_CXX_STANDARD` (default **20**) selects the standard used to *build* the modules.
- The *interface* requirement is `cxx_std_11`; a consumer may use any standard ≥ 11.
- `tests/header_contract` is always compiled at C++11, whatever the build standard is, and asserts the
  layout of the ABI structs.
- The standard is part of the build fingerprint (`distimgui_module_info.cxx_standard`), so a plugin
  built with another standard is visible in the identity report.

## Evidence

Three GCC configurations, same sources:

| Standard | Build | Tests |
|---|---|---|
| C++11 | ok | 12/12 |
| C++17 | ok | 12/12 |
| C++20 | ok | 12/12 |

The golden hashes are byte-identical across the three: the standard does not change what is drawn.
`module_identities` reports `std` 11, 17 and 20 respectively, and `header_contract` passes in all of
them because it is pinned to 11.

## Consequences

- No C++14/17/20 construct may enter a public header. The audit found none in the current code, and
  `header_contract` now keeps it that way.
- Build-standard mixing is recorded, not forbidden: with one shared libstdc++ the modules
  interoperate, and the identity lets a host decide whether to accept them.
- `-Wpedantic` at C++11 on third-party sources is unchanged (vendored files are compiled with `-w`).

## Alternatives

- **Require C++20.** Rejected: it closes the door on consumers who cannot move, for no benefit.
- **Support C++98.** Rejected: Dear ImGui requires C++11, and `nullptr`/`static_assert` are useful.
