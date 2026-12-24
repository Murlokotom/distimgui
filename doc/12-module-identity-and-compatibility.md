# 12. Module identity and compatibility

Every module answers two questions: *what exactly is this binary* and *which versions may its sources
be built against*. This document describes both, the data behind them and the checks that keep them
honest.

Normative design: [ADR 0013](decisions/0013-module-identity-and-compatibility.md).

## 1. Why two kinds of data

Dear ImGui has no binary compatibility between versions: `ImGuiContext`, `ImGuiWindow` and
`ImDrawList` change layout. A module built against 1.91 and loaded into an application built against
1.93 would corrupt memory, so such a combination is rejected regardless of what any range says.

The useful promise is different: *"this source tree can be rebuilt against 1.91 … 1.93"*. That is what
`compat[]` declares, and what the compatibility matrix verifies by actually building each version.

## 2. Identity

```c
typedef struct distimgui_module_info
{
    uint32_t struct_size;
    const char* module_id;        /* "distimgui.renderer.gl3" */
    const char* display_name;
    const char* module_version;   /* module semver, independent of Dear ImGui */
    const char* builder;          /* "distimgui" */
    const char* abi_hash;         /* 64 hex, doc/02-abi-contract.md section 7 */
    uint32_t abi_version;
    uint32_t built_imgui_version; /* IMGUI_VERSION_NUM */
    uint32_t build_flags;         /* shared / debug / sanitizers / 32-bit */
    uint32_t cxx_standard;
    const char* compiler;
    const distimgui_compat* compat;
    uint32_t compat_count;
    const distimgui_capability* capabilities;
    uint32_t capability_count;
} distimgui_module_info;
```

Measured for the static composition (`mingw-debug`):

```
modules: 14
module id                        version   std  imgui   compat  capabilities
distimgui.core                   0.1.0     20   19310   ok
distimgui.display.glfw.gl3       0.1.0     20   19310   ok      display.stack=glfw+opengl3
distimgui.fonts.stb              0.1.0     20   19310   ok      fonts.rasterizer=stb
distimgui.renderer.gl3           0.1.0     20   19310   ok      renderer.api=opengl3
...
```

`struct_size` is first so a newer reader can accept an older module and ignore unknown fields.

### Where the identity lives

| Composition | Symbol |
|---|---|
| static module | `distimgui_info_<target>()` |
| shared module | `distimgui_info_<target>()` and `distimgui_module_identity()` |
| monolithic bundle | `distimgui_module_identity()` (the bundle) plus `distimgui_info_<name>()` per packaged module |
| plugin (V5/V6/S8-3) | `distimgui_info_<target>()` and `distimgui_module_identity()` |

`dist_imgui_manifest` (generated per composition) lists every module the binary actually contains:
`distimgui_manifest_count/at/by_id`.

### Finding a module by id

```c
distimgui_module* module = distimgui_loader_open_by_id("./v4/bin", "distimgui.renderer.gl3");
```

The loader walks the shared libraries of the directory, opens each one and compares `module_id`; the
file name is irrelevant. `distimgui_loader_module_info(module)` returns the identity of the opened
module.

## 3. Compatibility

A declaration looks like this in CMake:

```cmake
distimgui_add_module(imgui_renderer_gl3
    ...
    COMPAT "imgui:19100:19399:2:2:docking:"
    CAPABILITIES "renderer.api=opengl3")
```

Format: `dependency:min:max:api_min:api_max:requires:forbids`, features `+`-separated (`docking`,
`viewports`, `obsolete_api`, `demo`, `freetype`). The default is the project range
(`DISTIMGUI_IMGUI_MIN`..`DISTIMGUI_IMGUI_MAX`) with the current ABI revision and `docking`.

`distimgui_add_module` generates `<target>_compat.h`, which the module compiles in:

```c
#if IMGUI_VERSION_NUM < 19100 || IMGUI_VERSION_NUM > 19399
#error "distimgui.renderer.gl3 supports Dear ImGui IMGUI_VERSION_NUM 19100..19399"
#endif
#if !defined(IMGUI_HAS_DOCK)
#error "distimgui.renderer.gl3 requires the docking branch of Dear ImGui"
#endif
```

A wrong version therefore fails at build time — in static and dynamic compositions alike, because the
check is in the module's own translation units, not in the loader.

### Loader policies

| Policy | Rule | Use |
|---|---|---|
| `exact` (default) | `abi_hash` equality | production |
| `range` | declared range + features accept the host | experiments with a rebuilt module |
| `any` | nothing | debugging |

`DISTIMGUI_COMPAT_POLICY=range|any` selects one; `distimgui_loader_set_policy()` overrides it.

## 4. Compatibility matrix

`tools/verify_compat.cmake` builds the project against several Dear ImGui tags with
`DISTIMGUI_VENDOR_MODE=download` (or `external`) and runs the headless tests. The result is recorded
in `doc/14-compatibility-matrix.md`. A range may only be widened after that run.

## 5. Tests

| Test | What it proves |
|---|---|
| `module_identities` | ids are unique, the hash matches, `cxx_standard` matches the build, every declared range accepts the Dear ImGui in use, `open_by_id` works (V4) |
| `abi_*` | modules agree with each other on the hash |
| `golden_*` | the drawn output is unchanged |
| `vendor_integrity` | the files we do keep in `third_party/` match `vendor.lock`; the downloaded trees match their archive hashes |
