# distributed_imgui

Dear ImGui as a set of independently buildable functional modules, with several packaging
variants (monolithic DLL, static library, per-module DLLs with dynamic or static core).

Status: **stage S4 complete** — V1 monolithic `libdist_imgui.dll` + import library ships both font
flavours and reproduces the static golden baselines byte for byte; the consumer executable drops
from 6.1 MB to 478 KB.

## What this is

Dear ImGui is normally vendored as four `.cpp` files compiled into the host application.
This project turns it into a **distributed build**:

- functional modules that can be built, versioned and packaged independently
  (`imgui_core`, `imgui_widgets`, `imgui_fonts`, renderers, platform backends, external libs);
- composition variants from a single static archive up to per-module shared libraries
  with a dynamically loaded core;
- an ABI contract that keeps module boundaries safe (single core owner, shared CRT,
  version hash check).

## Documentation

Start at [doc/README.md](doc/README.md). The normative document for module boundaries is
[doc/02-abi-contract.md](doc/02-abi-contract.md) (stage S1).

## Requirements

- Windows: MinGW-w64 GCC 16.2+ / Clang 23+ (UCRT64), CMake 4.5+, Ninja
- Linux: GCC 13+ / Clang 18+, CMake 4.5+, Ninja
- MSVC is **not** part of the primary matrix

## Quick start

```bash
cmake --preset mingw-debug
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

Presets are introduced at stage S2 together with the first buildable module.

## Contributing rules

Agent and contributor rules live one level up, in
[docs for agents](../AGENTS.md) and [../agents/](../agents/). Key rules: checkpoint every
serious change in git, format with `.clang-format`, never use a static CRT.

## License

Dear ImGui is MIT-licensed (see the vendored copies for their notices).
This project's own license is TBD.
