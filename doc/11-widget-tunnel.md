# 11. Widget call tunnel

The tunnel lets code call drawing functions of a module **by name**, without compiling against their
signatures. It exists so that an application, a binding, or a plugin can drive a widget library whose
exact parameter lists it does not know — including widgets that do not exist yet.

Normative design: [ADR 0012](decisions/0012-widget-call-tunnel.md).

## 1. Shape of a call

```c
#include "tunnel/distimgui_tunnel.h"

distimgui_call* call = distimgui_call_begin("imgui", "SliderFloat"); /* module may be NULL = "imgui" */
distimgui_call_push_str(call, "gain");       /* const char*   -> STR      */
distimgui_call_push_float(call, &gain);      /* float*        -> FLOAT    in/out */
distimgui_call_push_float(call, &minimum);
distimgui_call_push_float(call, &maximum);

int changed = 0;
if (distimgui_call_exec(call, &changed) != DISTIMGUI_CALL_OK)
{
    fprintf(stderr, "%s\n", distimgui_call_error(call));
}
distimgui_call_end(call);
```

A call object is reusable: `distimgui_call_reset()` drops the slots but keeps the allocation.

## 2. Slots

| Kind | Caller passes | Meaning |
|---|---|---|
| `INT` | `int*` | in/out integer; enums are ints |
| `FLOAT` | `float*` | in/out float |
| `DOUBLE` | `double*` | in/out double |
| `BOOL` | `int*` (0/1) | in/out `bool` |
| `STR` | `const char*` | input string |
| `BUF` | `char*` + capacity | in/out text buffer (`InputText`) |
| `VEC2` | `float[2]` | `ImVec2` by value, reference or pointer |
| `VEC4` | `float[4]` | `ImVec4` |
| `FLOATS` | `float*` + count | array, e.g. `PlotLines(values, count)` |
| `DOUBLES` | `double*` + count | array |
| `INTS` | `int*` + count | array |
| `PTR` | `void*` | opaque pointer (`ImDrawList*`, `ImTextureID`) |

Rules:

1. **Positional and prefix-based.** Slots are passed in declaration order. The caller may stop early:
   the module fills the remaining parameters from the C++ defaults in the header.
2. **One slot for in and out.** Because every slot is a pointer, the module writes results back into
   the caller's variable. There are no getters.
3. **Arrays carry their length.** `const float* values, int values_count` is one `FLOATS` slot; the
   count is `arg.count`. A fixed array parameter (`float col[4]`) requires `count == 4`.
4. **The result is an `int`.** `*result` receives 0/1 for `bool`, the value for `int`, 0 for `void`.
5. **Errors are codes**, never crashes: `DISTIMGUI_CALL_UNKNOWN_FUNCTION`,
   `TOO_FEW_ARGS`, `TOO_MANY_ARGS`, `KIND_MISMATCH`, `NO_BACKEND`.

## 3. Reflection

```c
distimgui_signature signature = {};
distimgui_call_describe("imgui", "SliderFloat", &signature);
/* min_args=4, max_args=6, returns=1,
 * kinds = { STR, FLOAT, FLOAT, FLOAT, STR, INT } */
```

`min_args` counts the slots that have no default. For overloaded names the first registered variant is
described.

## 4. Registering widgets

The Dear ImGui table is generated from `imgui.h` at build time:

```c
distimgui_tunnel_register_imgui();   /* include/tunnel/distimgui_tunnel_imgui.h */
```

A custom module does the same with its own table. `modules/imgui_custom_widgets` is the worked
example (S8-5): `GradientButton` has parameters Dear ImGui does not have, so its table is

```c
static const uint32_t kinds[] = {STR, VEC4, VEC4, VEC2, INT};      /* label, top, bottom, size, enabled */
static const distimgui_tunnel_entry entries[] = {
    {"GradientButton", 1, 5, 1, kinds, &AdaptGradientButton},
};
```

and the adapter turns the slots into a call of the module's own `distimgui_gradient_button()`. A
caller writes:

```c
distimgui_call* call = distimgui_call_begin("custom", "GradientButton");
distimgui_call_push_str(call, "deploy");
distimgui_call_push_vec4(call, top_rgba);      /* optional from here on */
distimgui_call_push_vec4(call, bottom_rgba);
int pressed = 0;
distimgui_call_exec(call, &pressed);
```

The runtime knows nothing about names or signatures: the table is the contract. An adapter must
validate the whole slot list *before* calling anything, because the registry tries overloads in order.

## 5. Generated table coverage

`tools/gen_tunnel.py` tunnels the functions whose parameters and result fit the ABI. Measured on Dear
ImGui 1.93.1-docking:

| | count |
|---|---|
| tunnelable | 284 |
| skipped | 137 |

Skips, with reasons in the generated `tunnel_coverage.txt`:

| Reason | Count |
|---|---|
| returns `float` / `ImVec2` / a pointer / a reference | 67 |
| `char*` with a non-`size_t` length, `float` arrays of another type, string arrays | 25 |
| records other than `ImVec2`/`ImVec4` (`ImTextureRef`, `ImGuiStyle`, `ImFont*`) | 17 |
| variadic (`Text`, `SetTooltip`, ...) | 14 |
| function pointers (`InputText` callbacks) | 10 |
| declared with `IMGUI_API` but defined in `imgui_demo.cpp` | 4 |

Consequence: `Text` is not tunnelable (`IM_FMTARGS`), `TextUnformatted` is. `Combo` is not
(string array), `BeginCombo` + `Selectable` are.

## 5.1 Plugin-side shim (IPLUGIN)

In isolated plugins the widget table is the host-facing side, while the plugin's upstream code
still calls `ImGui::...`. Each plugin compiles a small shim (`src/imgui_tunnel_shim.cpp`) that
forwards those calls through the UI tunnel (v4 API subset, current host v6) to the host's real context. The shim keeps fake
`ImGuiContext`/`ImGuiWindow`/font storage in sync with host snapshots (`get_frame_state`) and must
mirror layout state read directly by upstream code. In particular, `ImGuiWindow::DC.IsSameLine`
is updated on `SameLine`/`Bullet`/`NewLine`/item calls; without it block separators and list
lines can merge in plugin mode. Mode-parity tests can compare the exact geometry hash between
direct and isolated builds. See `doc/16-plugin-isolation.md`.

## 6. Test

`tests/tunnel_parity` draws the same window twice — once with direct Dear ImGui calls, once through the
tunnel — in two fresh contexts and compares the SHA-256 of the canonicalized draw data:

```
direct   : b1e9499672b56f8d37acf68c89ee7b9f6cf0a2c7f746659efaef804c81a56351
tunnelled: b1e9499672b56f8d37acf68c89ee7b9f6cf0a2c7f746659efaef804c81a56351
```

The test also covers: defaults (a call with a prefix), in/out (checkbox and slider keep their values),
overload resolution (`CollapsingHeader` with and without `bool*`), `describe()`, and every error code.

`ctest -R tunnel_parity`. It runs in every packing mode with `IPLUGIN_SUPPORT=ON`.

`tests/tunnel_custom` does the same for the custom widget, including the prefix rule (a call with one,
three and five slots), a disabled button and the separation of module namespaces (`("imgui",
"GradientButton")` and `("custom", "Button")` are both unknown):

```
direct   : bae9682cf2fde5a519a62561aacf43ac7bfa1d2c1c57f2a095e771799d8069f5
tunnelled: bae9682cf2fde5a519a62561aacf43ac7bfa1d2c1c57f2a095e771799d8069f5
```

## 7. Limits

- Results that do not fit `int*` are out of reach. Wrap them in a custom module function that returns
  an int (e.g. a width in pixels per mille).
- Function-pointer parameters are rejected: there is no portable conversion between `void*` and a
  function pointer.
- The table is not packaged yet (ADR 0012); `dist_imgui_widget_tunnel` is.
