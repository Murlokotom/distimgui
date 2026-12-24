# 0012. Widgets are callable by name, without knowing their signatures

Status: accepted
Date: 2026-12-24

## Context

A call through a C ABI needs a fixed signature. Dear ImGui has ~420 free functions in `namespace
ImGui`, each with its own parameter list, defaults and in/out pointers, and the user's requirement is
that a tunnel must not be tied to specific widget names or parameter lists — including custom widgets
with extra parameters.

Three designs were considered:

1. **One C entry point per widget** (`distimgui_button(const char*)`, ...). Rejected: it *is* the
   parameter list, copied and frozen; a custom widget would need another exported function.
2. **A struct per widget.** Rejected: same problem with a different shape, plus one more ABI type
   per widget.
3. **A tagged, positional argument list.** Chosen: the caller pushes typed slots; the module owns the
   signature and validates the list.

## Decision

### Client side (`src/widget_tunnel`, header `include/tunnel/distimgui_tunnel.h`)

```c
distimgui_call* call = distimgui_call_begin("imgui", "SliderFloat");
distimgui_call_push_str(call, "gain");
distimgui_call_push_float(call, &gain);      /* in/out: our variable */
distimgui_call_push_float(call, &minimum);
distimgui_call_push_float(call, &maximum);
int changed = 0;
int code = distimgui_call_exec(call, &changed);   /* 0 = ok */
distimgui_call_end(call);
```

- **Every slot carries a pointer**, so in and out parameters are the same thing: the module writes
  back into the caller's storage. There are no getters and no separate output list.
- **The return value goes to `int* result`**: 0/1 for `bool`, the value for an `int`, `0` for `void`.
- **A prefix is enough**: omitted trailing slots use the default expression written in the header.
  This is how `ImGuiSpec`-like parameter structs are avoided.
- **Arrays are one slot** carrying a pointer and a count (`DISTIMGUI_ARG_FLOATS/DOUBLES/INTS`), which
  matches `const float* values, int count`. A fixed array parameter (`float col[4]`) is a FLOATS slot
  with a required length.
- **`describe()` exists from the first version** (`distimgui_signature`): kinds, arity, whether the
  rest is optional, and the return class.
- A kind mismatch, wrong arity or an unknown name is an error code, never undefined behaviour.

Kinds: `INT`, `FLOAT`, `DOUBLE`, `BOOL`, `STR`, `BUF`, `VEC2`, `VEC4`, `FLOATS`, `DOUBLES`, `INTS`,
`PTR`. The ABI has no ImGui type in it: `VEC2` is a `float[2]`, `BUF` is a `char*` plus a capacity.

### Module side (`modules/imgui_widgets_tunnel`)

`tools/gen_tunnel.py` reads `imgui.h` with libclang and emits one adapter per tunnelable function:

- validates every provided slot against the expected kind;
- supplies the header's default for omitted slots (a pointer default of `NULL` becomes `nullptr` —
  passing a pointer to a local `bool` for `p_open = NULL` would draw a close button);
- reads in/out slots into locals, calls the real function, writes the locals back;
- registers `{name, min_args, max_args, returns, kinds, adapter}` in the module registry.

The table is generated at build time, so it cannot drift from the header the modules were compiled
against. 284 of 421 functions are tunnelable; the 137 skips are listed in `tunnel_coverage.txt` and
fall into five groups: results that do not fit `int*` (`float`, `ImVec2`, pointers), variadic
functions, function-pointer parameters, string arrays (`const char* items[]`), and records other than
`ImVec2`/`ImVec4`.

### Overloads

Names are unique per module except where Dear ImGui overloads a function (`CollapsingHeader` with and
without `bool*`). The registry tries the candidates in declaration order; an adapter validates the
whole list before it calls anything, so a rejected candidate has no side effects.

## Consequences

- The application never mentions a widget signature; adding a widget is a table entry, not new ABI.
- S8-5 adds `GradientButton` as a second module with its own table; nothing in the tunnel changes.
- `describe()` makes the tunnel usable by bindings and by a debug inspector.
- **Cost:** ~3 KB of generated adapter code per function and one indirect call per widget. The parity
  test measures the result rather than the cost: the same UI drawn directly and through the tunnel
  produces byte-identical draw data (`tunnel_parity`).
- The generated table is *in-tree*: `dist_imgui_widget_tunnel` (the client) is packaged, the table
  is not, because exporting it would drag a module target into every composition's export set. A
  packaged consumer registers its own table with `distimgui_tunnel_register_module`.
- Thread safety: the registry is a plain vector; registration happens during start-up.

## Alternatives

- **Generate a header with one C function per widget.** Rejected: it is the ABI version of the
  problem, and it would need a rebuild for every custom widget.
- **Encode the signature in the call (a format string).** Rejected: typed slots already carry the
  kinds, and a format string is a second, unchecked source of truth.
- **Return values through a tagged union.** Rejected in favour of `int* result`; a float-returning
  widget is rare and can be wrapped by a custom module function.
