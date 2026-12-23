# V3 — monolithic static archives

Status: implemented (stage S2)

Practical instructions (flags, artifacts, consumer recipes): [../10-build-variants-guide.md](../10-build-variants-guide.md).

The reference composition: every functional module is a separate static archive, all of them are
linked into one executable. No DLL boundaries, therefore no ABI machinery is exercised — but the
module map, the contracts and the test gate are.

## 1. Artifacts

Per configuration (`build/<preset>/modules/<module>/`):

| Archive | Content |
|---|---|
| `libdist_imgui_abi.a` | `distimgui_abi_hash()`, `distimgui_abi_version()`, `distimgui_build_profile()` |
| `libimgui_core.a` | `imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp` |
| `libimgui_widgets.a` | `imgui_widgets.cpp` |
| `libimgui_demo.a` | `imgui_demo.cpp` |
| `libimgui_fonts_stb.a` | font facade over `ImFontAtlasGetFontLoaderForStbTruetype()` |
| `libimgui_fonts_freetype.a` | font facade over `ImGuiFreeType::GetFontLoader()` + `misc/freetype` |
| `libimgui_renderer_null.a` | headless platform + renderer used by the test harness |
| `libimgui_platform_glfw.a` | GLFW platform, multi-viewport lifecycle |
| `libimgui_renderer_gl3.a` | OpenGL3 renderer, per-viewport rendering |

## 2. Composition

```
exe
 ├── imgui_demo        (public API only)
 ├── imgui_widgets  ==core==>  (internal API, bidirectional)
 ├── imgui_fonts_<one of stb|freetype>
 ├── imgui_renderer_<null|gl3>
 ├── imgui_platform_glfw (optional)
 └── dist_imgui_abi
```

`imgui_core` is present exactly once (ADR 0001, `02-abi-contract.md` §2).

## 3. The core ↔ widgets cycle

The dependency is bidirectional (`01-source-map.md` §3), which static archives normally cannot
resolve in one pass. It works here because CMake lists `imgui_core` more than once on the link
line; the linker re-scans it and resolves the widget references.

When linking manually, either repeat the archive or use a group:

```bash
g++ main.o -Wl,--start-group libimgui_core.a libimgui_widgets.a -Wl,--end-group -o app
```

Do not "fix" the cycle by merging the modules: the split is the deliverable.

## 4. Consuming

In-tree:

```cmake
add_subdirectory(distributed_imgui)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE imgui_core imgui_widgets imgui_fonts_stb imgui_renderer_gl3
                                 imgui_platform_glfw)
```

Manually:

```bash
g++ -std=c++20 -I distributed_imgui/include -I distributed_imgui/third_party/imgui \
    main.cpp -Wl,--start-group libimgui_core.a libimgui_widgets.a -Wl,--end-group \
    libimgui_fonts_stb.a libimgui_renderer_null.a libdist_imgui_abi.a -o app
```

The host must call the module entry points explicitly; there is no implicit registration:

```cpp
ImGui::CreateContext();
distimgui_fonts_apply();              // choose the rasterizer
ImGui::GetIO().Fonts->AddFontFromFileTTF(...);
distimgui_platform_init(window, 1);   // only for a real platform module
distimgui_renderer_init(nullptr);
```

## 5. Font module choice is a build-time decision here

`imgui_fonts_stb` and `imgui_fonts_freetype` export the same symbols, so only one can be linked.
V3 therefore produces two test hosts:

```
dist_imgui_test_host_stb.exe
dist_imgui_test_host_freetype.exe
```

Runtime switching between rasterizers becomes possible only in the dynamic variants (V4/V5).
This limitation is a property of static linking, not of the module design.

## 6. Verification (measured)

| Check | Result |
|---|---|
| `ctest --test-dir build/mingw-debug` | 4/4 pass (`abi_stb`, `abi_freetype`, `golden_stb`, `golden_freetype`) |
| ABI hashes across loaded modules | identical (`924dfcdf...`) |
| `golden_stb` aggregate | `cf44aca2ce8120e92f614f66b2b43a24a0dab32b18278059d512be24c51face0` |
| `golden_freetype` aggregate | `de5e2e83fbc5378e8da50cdb2e0b831a995036eb36648866fb6fe1e50c6bdf26` |
| gcc 16.2 vs clang 23.1, same font module | identical hashes (strict level holds) |
| repeated runs | identical (deterministic) |

The two font modules differ on all 300 frames, which is the expected and required outcome
(`07-testing.md` §3).

## 7. Limitations

- Content duplication: every executable carries its own copy of the library.
- No hot reload, no driver swap at runtime.
- Updating the vendored Dear ImGui rebuilds every module (lockstep, by design).
- Multi-viewport is available only when a real platform module is linked; the null platform used by
  the harness is single-viewport by definition.

## 8. Why this variant comes first

It is the cheapest way to prove the module map and the contracts: a mistake in the split shows up
as a link error or a golden mismatch, not as a subtle heap corruption across a DLL boundary.
V1, V4 and V5 are extensions of this baseline.
