# 0007. V5 needs an explicit symbol export and a two-pass bootstrap

Status: accepted
Date: 2026-12-24

## Context

V5 places the runtime in the executable and the peripheral modules in DLLs. On PE the dependency
must be one-directional: a DLL cannot be linked against an executable that is itself linked against
that DLL.

Two facts were measured while implementing it:

1. **`-Wl,--export-all-symbols` on an executable exports only what the executable references.**
   The first attempt exported 336 symbols out of the runtime's full set; the font plugin then failed
   with `undefined reference to ImGui::GetCurrentContext`, `ImFontAtlasGetFontLoaderForStbTruetype`
   and `ImFontAtlas::SetFontLoader`.
2. The plugin's `dist/*` entry points cannot be imported by the executable, because that would
   recreate the cycle.

## Decision

1. The executable's export set is generated explicitly as a `.def` file from the runtime static
   library (`tools/gen_def.cmake`, `nm -g --defined-only`). Measured result: **2446 exported
   symbols**.
2. The build is scripted as two passes (`tools/build_v5.cmake`): pass 1 links the executable and
   produces its import library, pass 2 links the plugins and runs the tests.
3. The executable loads the plugins with `LoadLibrary` and binds their `dist/*` functions through
   the generated facade table, verifying every plugin's ABI hash first.
4. Demo windows move behind a module interface (`distimgui_demo_show_window`), so no plugin calls
   into another binary's symbols implicitly.

## Consequences

- `cmake --preset mingw-debug-v5` alone is insufficient; the bootstrap script is the supported
  entry point. This is a documented property of the variant, not a bug.
- The executable exports its entire runtime surface. That is broader than V4's DLL exports and is
  unavoidable: the plugins need the internal API.
- Golden baselines were regenerated once, deliberately, because the host now draws the demo through
  the module interface.
- V5 is validated by the test host (2/2); an interactive demo for it is not built yet.

## Alternatives

- **Let the executable link the plugins' import libraries.** Rejected: recreates the cycle.
- **Make plugins resolve every ImGui symbol at run time** (no import at link time). Rejected: the
  plugins call ~600 functions; a per-call trampoline would cost more than the plugin model is worth.
- **Build the runtime as a thin DLL and link it into both sides.** Rejected: that is V4, not V5.
