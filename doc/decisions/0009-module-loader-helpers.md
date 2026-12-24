# 0009. Module loading is a library helper, not application code

Status: accepted
Date: 2026-12-24

## Context

Loading a module by hand means, for every module, in every application:

```
LoadLibrary(path) → GetProcAddress("distimgui_renderer_init") → ... ×4
                  → read "distimgui_abi_hash" → compare → remember to FreeLibrary
```

The hot-swap demo did exactly that: about 120 lines of infrastructure (`Library`, `RendererApi`,
`PlotApi`, three load functions, an unload function, ABI checks) that has nothing to do with the
application's purpose. Every consumer would rewrite it, and any of them could forget the ABI check —
which turns a version mismatch into a crash inside a driver call instead of a clear error.

## Decision

The project ships `dist_imgui_loader` (ADR-visible API in `include/loader/distimgui_loader.h`):

- one generic `distimgui_loader_open/close/symbol` that opens a library and **verifies the ABI hash**
  (accepting both `distimgui_abi_hash` from a module that defines it and `distimgui_plugin_abi` from
  a plugin that imports it);
- one typed handle per module kind — `fonts`, `plot`, `renderer`, `platform` — each with open,
  kind-specific calls, and close. The handle is opaque: the header exposes functions, never a struct
  of pointers, so the layout is not part of the ABI;
- a thread-local `distimgui_loader_error()` with a human-readable reason for the last failure.

The typed handles resolve the whole contract at open time, so a missing entry point is reported
before the first frame, not at an arbitrary call site.

## Consequences

- Applications do not call OS loader APIs at all; the demo went from 560 to 436 lines.
- The ABI check cannot be forgotten: it is inside `open`.
- The loader is part of the package, so `find_package(DistImgui)` delivers `DistImgui::dist_imgui_loader`.
- **Maintenance cost:** the loader duplicates the module contract. When a module gains an entry point,
  the loader must gain a wrapper. This is deliberate: a small, generated-if-needed duplication in one
  place versus the same code copied into every application.
- Resolving by name means the loader cannot be used before the module exists — that is the point.

## Alternatives

- **Leave loading to the application.** Rejected: repeated code and forgettable safety checks.
- **Return a struct of function pointers.** Rejected: the struct layout becomes ABI, and every module
  kind change breaks binary compatibility of the loader itself.
- **Generate the loader from the generated bindings.** Considered and kept as a future option: today
  the surface is small (four kinds), and hand-written wrappers are easier to read and debug. The
  tunnel work (ADR 0011) will decide whether generation is worth it.
