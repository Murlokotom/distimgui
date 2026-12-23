# 0006. Dynamic facade is generated from the headers, with an untyped slot table

Status: accepted
Date: 2026-12-24

## Context

V2 must let a host call Dear ImGui without linking an import library. The public surface is large:
619 `IMGUI_API` declarations, 90 inline functions, variadic helpers, methods, overloads, default
arguments and attributes. Hand-written forwarders are not maintainable and would drift from
upstream on every update.

Three mechanisms were considered:

1. **Symbol lookup per function** (`GetProcAddress`/`dlsym` for each mangled name). Rejected: 600+
   lookups, mangled names are not a stable contract, and overload resolution would have to be
   re-implemented by hand.
2. **Typed function-pointer table whose header includes `imgui.h`.** Rejected: circular — the
   table's entries need types that are defined inside the very header the table is included from.
3. **Untyped slot table (`void*`) plus a generated header** where each declaration is replaced by
   an inline forwarder that casts its slot to the exact function type.

## Decision

Option 3, implemented by `tools/gen_facade.py` using libclang:

- the generator parses `imgui.h` (and the project's `dist/*.h`), and for every non-inline
  declaration emits an inline definition that keeps the **original source text** (so default
  arguments, attributes, `const` and parameter names survive) and appends a body calling the table;
- the table is `struct DistImguiApi { void* fn_0; ... }`, so its header needs no Dear ImGui types;
- the DLL side compiles generated typed wrappers (`call_N`) and fills the slots with their
  addresses — no member-function-pointer casts, no undefined behaviour;
- variadic functions delegate to the matching `<Name>V` function with `va_start`/`va_end`;
- the facade embeds the ABI hash it was generated for, and the loader refuses a mismatch.

## Consequences

- The facade tracks upstream automatically: regenerating after an update is a build step, not a
  merge.
- Default arguments and attributes are correct by construction because the declaration text is
  reused rather than re-synthesised.
- Every forwarded call costs one indirect hop. Accepted: V2 is for deployment flexibility, not for
  hot paths.
- Constructors, destructors and operators **cannot** be forwarded (a constructor cannot be invoked
  through a function pointer). Hosts obtain such objects from the library instead of constructing
  them. This is a documented, visible limitation.
- Four declarations with raw function-pointer parameters (`Combo`, `ListBox`, `PlotLines`,
  `PlotHistogram` getter variants) are skipped today and listed in `coverage.txt`. Growing that list
  is a defect, not a maintenance strategy.
- The generator requires Python plus libclang, both already present in the build environment; no
  download at build time.

## Alternatives

- **Hand-written forwarders.** Rejected: 616 declarations, guaranteed drift.
- **`GetProcAddress` per function.** Rejected: fragile naming, 600+ lookups, manual overload
  handling.
- **C API (cimgui-style) as the only surface.** Rejected for now: it would not let host code look
  like ordinary Dear ImGui, which is the explicit requirement for this variant.
