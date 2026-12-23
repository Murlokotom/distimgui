# V5 — static runtime in the executable, peripheral modules as plugins

Status: implemented (stage S6)

Practical instructions (flags, artifacts, consumer recipes): [../10-build-variants-guide.md](../10-build-variants-guide.md).

The runtime (core + widgets) is linked **into the executable**. The peripheral modules are DLLs that
import the Dear ImGui symbols **from the executable**, and the executable resolves their `dist/*`
entry points at run time.

## 1. Why it needs a bootstrap

On PE there is no way to link an executable and a DLL against each other in one pass: the DLL needs
the executable's import library, and the executable would need the DLL's. V5 breaks the cycle by
making the dependency one-directional:

1. the executable is linked first, exporting the runtime symbols and producing an import library;
2. the plugin DLLs are linked against that import library;
3. at run time the executable loads the plugins and binds their `dist/*` functions through the
   generated facade table.

That ordering cannot be expressed in a single CMake configure, so it is scripted:

```bash
cmake -DSOURCE_DIR=<repo> -DPRESET=mingw-debug-v5 -P tools/build_v5.cmake
```

`DISTIMGUI_V5_PLUGINS=OFF` builds pass 1 (executable only); the script then re-configures with the
plugins enabled.

## 2. Exporting the runtime

`-Wl,--export-all-symbols` on an executable is **not** enough: only symbols the executable itself
references are exported. Measured: 336 exported symbols instead of the required set, which left
`ImGui::GetCurrentContext`, `ImFontAtlasGetFontLoaderForStbTruetype` and others unresolved in the
plugins.

The fix is an explicit `.def` file generated from the static library (`tools/gen_def.cmake`,
`nm -g --defined-only`): **2446 exported symbols**, which covers the whole runtime including the
internal API used by the fonts and ImPlot modules.

## 3. Loading the plugins

`dist_imgui_v5` (`src/v5/loader_v5.cpp`) loads every configured DLL (compile-time list
`DISTIMGUI_V5_MODULES`), verifies each one's `distimgui_abi_hash` against the hash the facade was
generated for, and fills the API table by resolving the `dist/*` names (the generated
`distimgui_api_bindings.cpp` provides slot → name).

Unresolved symbols are a hard failure; the process never continues with a half-filled table.

## 4. Module interface change

The demo windows moved behind the module boundary: `distimgui_demo_show_window()`
(`include/dist/distimgui_demo.h`) is now the only way to open the Dear ImGui demo. A plugin cannot
call `ImGui::ShowDemoWindow` from another binary, and the demo module is a plugin in this
composition.

Golden baselines were regenerated once because of this, deliberately: the host now draws the demo
through the module interface and no longer opens the About window at frame 0.

## 5. Verification (measured)

| Check | Result |
|---|---|
| `abi_v5` | passes: every plugin reports the expected ABI hash |
| `golden_v5` | passes: byte-identical to the V1/V2/V3/V4 baselines |
| exported symbols from the executable | 2446 (`runtime_exports.def`) |
| plugin count | 9 (demo, fonts stb/freetype, null renderer, ImPlot, ImPlot3D, GLFW, GL3, Win32, DX11) |
| all five compositions | 4/4, 2/2, 3/3, 4/4, 2/2 |

## 6. Limitations

- Two-pass build; a plain `cmake --preset mingw-debug-v5` without pass 1 fails at link time by
  design (the import library does not exist yet).
- The executable exports its whole runtime surface (2446 symbols). Unlike V4's DLL exports this is
  unavoidable: the plugins genuinely need the internal API.
- No demo application for V5 yet; the variant is validated by the test host.
- Plugin list is fixed at build time (`DISTIMGUI_V5_MODULES`), not discovered at run time.
