# 08. Risk register

Status: draft
Stage: S7

Likelihood and impact are qualitative. Every risk names the trigger that tells us it materialised,
and the mitigation that is already in place (or the acceptance decision).

## Technical risks

| # | Risk | Impact | Likelihood | Trigger | Mitigation |
|---|---|---|---|---|---|
| R1 | MinGW auto-import of **data** (`GImGui`) changes behaviour after a toolchain upgrade | high | low | plugins crash on first frame, or `GImGui` resolves to a separate copy | verified by golden parity across V4; V5/V6 already avoid it by exporting explicitly; spike notes in ADR 0005 |
| R2 | `--export-all-symbols` exports an internal surface that upstream may rename | medium | medium | plugins fail to link or load after an upstream update | lockstep rebuild + ABI hash; the export set is regenerated from the same headers |
| R3 | Facade generator skips declarations it cannot forward | medium | low | a consumer gets a link error for `Combo`/`ListBox`/`PlotLines`/`PlotHistogram` getter variants, or for a type with a non-trivial constructor | skipped list is emitted into `coverage.txt` and documented (`03-facade.md` §5-6); failure is a link error, never silent |
| R4 | Facade generation depends on libclang/Python | medium | medium | configure fails or generated code is wrong after a libclang upgrade | generator is version-independent by design (AST only); the build fails loudly; the generated code is committed? no — regenerated, so CI must run it |
| R5 | Golden baselines are sensitive to host changes | medium | medium | `golden_*` fails without a rendering change | happened once (demo moved behind a module interface, `distimgui_demo_show_window`) and was regenerated deliberately in one commit |
| R6 | V5/V6 need a two-pass bootstrap | medium | high (by design) | `cmake --preset mingw-debug-v5` fails at link time | `tools/build_v5.cmake` is the supported entry point; documented in every V5/V6 doc |
| R7 | Debug artefacts are very large because everything is exported | low | high | archive sizes (V4 ImPlot DLL 23 MB) | Release builds shrink them; exports are required for the plugin model |
| R8 | Packaging excludes V5, V6 and the minimal profile | low | high (known) | `find_package(DistImgui)` misses plugin targets | documented in `doc/05-build-system.md`; those compositions are shipped as directories (`exec/`, `v5/bin`) |
| R9 | `GImGui` is a plain global, not thread-local | high | low | multi-threaded UI access | single-threaded use is the documented assumption (`02-abi-contract.md` §3); rendering from one thread only |
| R10 | Third-party sources drift from the pin | medium | low | a build uses headers other than the pinned tag | the trees are no longer committed (ADR 0017); archives are sha256-checked against `cmake/vendor_pins.cmake`, and the ABI hash covers the headers actually compiled |
| R11 | An executable that exports 2446 symbols is unusual | medium | low | loader or anti-malware interference on a customer machine | V5 is opt-in; V4/V3 are the recommended shipping shapes |
| R12 | Accidental static CRT linkage breaks heap sharing | high | low | crashes on cross-module free | rule in `agents/build.md` section 2; enforced by the `shared_crt` CTest in every composition |
| R13 | Tunnel adapters duplicate the parameter lists they call | medium | low | a widget changes upstream and the tunnel still compiles but passes wrong defaults | the table is generated from the same `imgui.h` in the same build (no hand-written copy); `tunnel_parity` compares draw data of the tunnelled UI with direct calls, so a drifting default shows up as a hash mismatch |

## Process risks

| # | Risk | Impact | Likelihood | Trigger | Mitigation |
|---|---|---|---|---|---|
| P1 | Golden baselines updated to make a test pass | high | medium | a baseline change without a rendering reason | rule in `agents/testing.md` §7; baseline diffs are visible in commits |
| P2 | Variant sprawl: seven compositions, none of them "the product" | medium | high | nobody knows which shape to ship | README and `09-roadmap.md` state the intended default: V3 for simplicity, V4 when a DLL is required, V6 when only the renderer must be swappable |
| P4 | An ignore pattern silently hides source files | high | medium | a fresh clone cannot build | happened: `dist/` in `.gitignore` ignored `include/dist/`, so the public contract headers were never committed; patterns are now anchored to the repository root and a clone-build check is part of the release routine |
| P3 | Documentation drifts from the implementation | medium | medium | code changes without doc changes | same-commit rule (`AGENTS.md` invariant 6); ADRs for irreversible choices |

## Accepted limitations (not risks to fix)

- `imgui_core` and `imgui_widgets` cannot be separate DLLs (ADR 0005).
- No ABI compatibility across Dear ImGui versions; lockstep only.
- Multi-viewport is not covered by the automated gate; it is manual (`interactive`).
- V5/V6 have no interactive demo; they are validated by tests.

## Open items

1. CI on a hosted runner: `tools/run_ci.cmake` is the entry point, wiring it to a service is a
   deployment task.
2. A Linux composition (S8 in `09-roadmap.md`): the module map and the contract are portable, the
   packaging and the plugin bootstrap are not.

Cross-variant parity and the per-variant matrix are no longer open: `tools/run_ci.cmake` builds all
seven compositions, compares the frame hashes of V1..V5 against V3, exercises the installed package
and verifies that a fresh clone builds.
