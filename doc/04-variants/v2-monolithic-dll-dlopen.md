# V2 — monolithic DLL loaded at run time

Status: implemented (stage S5)

Practical instructions (flags, artifacts, consumer recipes): [../10-build-variants-guide.md](../10-build-variants-guide.md).

The same `libdist_imgui.dll` as V1, but the host does **not** link an import library. The library is
loaded explicitly, and every call goes through a generated facade. The host source stays ordinary
Dear ImGui code.

## 1. Artifacts

| Artifact | Purpose |
|---|---|
| `libdist_imgui.dll` | the library (same bundle as V1) |
| `libdist_imgui.dll.a` | **not used** by a V2 host |
| `libdist_imgui_dyn.a` | loader + compile-time metadata; the only thing the host links |
| `build/<preset>/facade/include/imgui.h` | generated header with forwarders (ADR 0006) |

Measured: the V2 test host is **517 097 bytes**, and its PE import table contains **no**
`libdist_imgui.dll` — the library is not a static dependency at all.

## 2. Consumer integration

```cmake
add_subdirectory(distributed_imgui)

add_executable(app main.cpp)
target_include_directories(app BEFORE PRIVATE "${CMAKE_BINARY_DIR}/facade/include")
target_include_directories(app PRIVATE "${PROJECT_SOURCE_DIR}/distributed_imgui/include")
target_link_libraries(app PRIVATE dist_imgui_dyn)   # no Dear ImGui import library
```

`imgui.h` resolves to the generated facade copy; `imconfig.h` still comes from the vendored tree.

## 3. Initialization

```cpp
#include "dyn/distimgui_dyn.h"

int main()
{
    const int status = distimgui_dynamic_load(nullptr);   // or an explicit path
    if (status != 0)
    {
        return status;                                    // error already printed
    }

    ImGui::CreateContext();                               // ordinary Dear ImGui from here on
    ...
}
```

- `distimgui_dynamic_load(nullptr)` uses the `DISTIMGUI_LIBRARY` environment variable, otherwise
  `libdist_imgui.dll` (`libdist_imgui.so` on Linux).
- It resolves exactly one symbol, `distimgui_api_table`, then verifies `distimgui_abi_hash`.
- Return codes: `1` cannot load, `2` table symbol missing, `3` null table, `4` hash symbol missing,
  `5` **ABI mismatch**.

Verified: copying the DLL to `renamed_runtime.dll` and setting `DISTIMGUI_LIBRARY` makes the same
binary run against it — the binary is genuinely decoupled from the file name and location.

## 4. What the host may and may not do

| Allowed | Not allowed |
|---|---|
| any forwarded function (616 of them) | the 4 declarations with raw function-pointer parameters (`Combo`, `ListBox`, `PlotLines`, `PlotHistogram` getter variants) |
| inline functions from the header | constructing `ImFontAtlas`, `ImDrawList`, `ImDrawData`, `ImGuiTextBuffer` directly (documented in `03-facade.md` §9) |
| `dist/*` interfaces (fonts, platform, renderer, null) | mixing the generated `imgui.h` with the vendored one in one translation unit |

## 5. Verification (measured)

| Check | Result |
|---|---|
| `abi_stb` | passes: facade 616 entries, hash `924dfcdf...` matches the library |
| `golden_stb` | passes: **byte-identical** to the V1/V3 baselines |
| `negative_abi_stb` | passes: a deliberately wrong expected hash is refused with status 5 |
| PE import table | no `libdist_imgui.dll` |
| runtime rename + `DISTIMGUI_LIBRARY` | works |

## 6. Cost of the indirection

Every forwarded call is an indirect call through the table (one extra load and jump). Inline
functions pay it per call. Measured impact on the demo is negligible (300 frames run in the same
order of time as V1), but for hot loops a host should prefer the static variants or use the
inline-friendly subset.

## 7. When to choose V2

- the application must start without Dear ImGui present, or must tolerate a missing/mismatched
  library gracefully;
- the DLL is shipped separately from the executable and may be swapped (hot reload, A/B,
  per-machine builds);
- the host is built by a different toolchain than the library, as long as the Itanium C++ ABI and
  the exact headers match.

Otherwise V1 is simpler and faster: same artifact, ordinary linking.

## 8. Limitations

- ABI lockstep is still mandatory; the hash protects against mixing, it does not create
  compatibility.
- The facade is C++-only.
- Skipped declarations are a hard link error if used.
