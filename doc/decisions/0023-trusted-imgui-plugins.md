# 0023. Trusted Dear ImGui plugins (real headers, generated function table, ABI probe, recovery)

- Status: accepted
- Date: 2026-12-31

## Context

The C-ABI isolated plugin class (ADR 0018) keeps third-party plugins away from Dear ImGui headers,
but widget libraries such as ImPlot, ImPlot3D and ImAnim call hundreds of `ImGui::` functions,
read `imgui_internal.h` state and rely on exact `ImGuiContext` layouts. Mirroring that surface
through the UI tunnel is fragile and grows without bound.

A second plugin class is allowed to trust the host's Dear ImGui layout. It is still isolated from
host symbols (it links no `imgui` or `distimgui` library), but it compiles the host's exact copies
of `imgui.h` and `imgui_internal.h` and calls the host through one generated table of C++ function
pointers. There is no argument serialization: every call keeps its real signature.

## Decision

### Plugin class and descriptor

- `distimgui_plugin_export.isolation = DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI (2)` plus
  `flags = DISTIMGUI_PLUGIN_FLAG_TRUSTED` marks a trusted plugin. The existing
  `DISTIMGUI_PLUGIN_ISOLATION_C_ABI (1)` class and its UI tunnel are unchanged.
- Trusted plugins declare host services `7` as their minimum. The loader still accepts old C-ABI
  descriptors whose `struct_size` covers only the original v1 fields; appended fields are ignored
  unless covered by `struct_size`.
- Appended descriptor fields: `imgui_abi()` (ABI probe), lifecycle hooks `after_load`,
  `before_unload`, `begin_frame`, `end_frame`, and `recover(state, host, new_context, &reason)`.
  The existing `init`, `shutdown`, `frame` and `manifest_json` keep their meaning.

### Generated function table and forwarders

`tools/gen_trusted_imgui.py` parses `imgui.h` and `imgui_internal.h` with libclang and emits:

- `distimgui_imgui_function_table.h`: one function-pointer slot for every non-variadic
  `IMGUI_API` function, global helper, method, constructor and destructor declared in those
  headers (currently 1200 slots). Methods and constructors take an explicit receiver pointer; the
  host fills the slots with real functions plus small thunks.
- `distimgui_imgui_plugin_forwarders.cpp`: plugin-side definitions of every such function that
  call the host table. Variadic functions (18) open a `va_list` and call their non-variadic `*V`
  companion, which is itself forwarded. The plugin also defines its private global `GImGui` and
  `ImGuiTextBuffer::EmptyString` locally; `imgui_internal.h` inline helpers therefore operate on
  the real context memory.
- `distimgui_imgui_abi_probe.cpp`, `distimgui_imgui_abi.h`: the ABI descriptor compiled into both
  the host and the plugin.
- Installed package files: headers go to `include/host/`, generated sources to
  `share/distimgui/trusted/`; the CMake package exposes `DistImgui_TRUSTED_IMGUI_FORWARDERS` and
  `DistImgui_TRUSTED_IMGUI_ABI_PROBE`.

### Context binding

Host services version 7 appends:

- `imgui_context`: the one host `ImGuiContext*`;
- `imgui_function_table`: the filled table;
- `imgui_abi`: the host ABI probe;
- `imgui_bind_context(user, context)`: returns non-zero unless `context` is the host's current
  context.

The generated helper `distimgui_trusted_imgui_bind(host, &reason)` checks services version/size,
table version and size, calls `imgui_bind_context` (a foreign context is rejected), sets the
plugin's private `GImGui` to the host context and verifies `ImGui::GetCurrentContext()` through
the table returns the same pointer. `SetCurrentContext` is forwarded like any other function and
is never the binding mechanism.

### ABI probe

The probe records Dear ImGui version, descriptor version, pointer size, compiler family/string,
a broad set of `sizeof` values and `offsetof` field offsets, a hash of all of them and an imconfig
hash covering compile-time switches (`IMGUI_DISABLE_*`, `IMGUI_USE_WCHAR32`, freetype/stb,
math operators, allocator mode). The loader compares the probe on `plugin_open`, before `init()`:

- version, pointer size, every size/offset entry, layout hash and imconfig hash must match;
- compiler family must be GCC or Clang on both sides; GCC and Clang are accepted cross-wise
  (Itanium C++ ABI and shared UCRT/libstdc++ runtime on MinGW-w64, Itanium ABI on Linux).
  MSVC and unknown families are rejected. This is measured by the test suite: a GCC-built host
  loads and runs the Clang-built fixture. The reverse direction uses the same ABI rules.

Mismatches close the library and report the offending size/offset/version/imconfig in
`distimgui_loader_error()`.

### Lifecycle and recovery

- `init` is followed by `after_load`; `shutdown` is preceded by `before_unload`.
- The host calls `begin_frame`, then the existing `frame`, then `end_frame` around each frame.
- Every callback crossing the DLL boundary is wrapped in `catch (...)`; an exception is converted
  into a non-zero loader result and the plugin is marked `disabled_after_error`.
- On a trusted-plugin boundary error, `Runner` unloads the failing plugin, records a
  `DisabledPlugin` entry with the mandatory text `plugin disabled after error: <module>: <reason>`,
  destroys the display and ImGui context, recreates the context/display/fonts, then calls each
  remaining trusted plugin's `recover(state, host, new_context, &reason)` so its state survives and
  its private `GImGui` is rebound. Plugins that fail recovery are disabled the same way. Finally
  `RunnerParams::plugin_recovery` is called with path/module/message.
- `Runner` exposes `DisabledPluginCount/Path/Status` and draws a "Plugin status" window containing
  the status text whenever disabled plugins exist.

## Consequences

- Trusted plugins can compile upstream widgets, ImPlot/ImPlot3D and `imgui_internal.h` code
  unchanged while still importing no host symbol; their TLS/CRT can be shared (tests use the
  normal shared runtime so C++ exceptions cross the boundary).
- Host services version is now 7; UI tunnel remains version 6 and the C-ABI class is unaffected.
- Adding an `IMGUI_API` function or changing Dear ImGui requires regenerating the table/probe and
  rebuilding the host and trusted plugins; the ABI probe rejects stale binaries at load.
- No argument serialization or per-function UI tunnel growth is needed for trusted plugins.
