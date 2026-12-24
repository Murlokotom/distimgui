# 03. Dynamic facade (V2)

Status: draft
Stage: S5 (implemented)

V2 loads the shared library at run time instead of linking an import library. The host still
writes ordinary Dear ImGui code; the indirection is generated.

## 1. Why a generator

The public surface is **616 forwardable declarations** (619 `IMGUI_API` minus a few that are
inline-only). Hand-writing forwarders for that is not maintainable and would drift from upstream
on every update. The facade is therefore generated from the headers with clang's own parser
(`tools/gen_facade.py`, libclang), and the generator is the only thing that changes when Dear ImGui
changes.

## 2. Generated artifacts

```
build/<preset>/facade/
├── distimgui_api_table.h      struct DistImguiApi { void* fn_0; ... }; + getter declaration
├── distimgui_api_table.cpp    DLL-side typed wrappers + table definition
├── coverage.txt               forwarded / skipped report with reasons
└── include/
    ├── imgui.h                the header with declarations replaced by forwarders
    └── dist/*.h               same treatment for the project's own interfaces
```

The bundle compiles `distimgui_api_table.cpp`; the host compiles the forwarders by including the
generated `imgui.h` (the facade include directory is placed before the vendored one).

## 3. How a forwarder looks

Source of truth (real header):

```cpp
IMGUI_API bool Button(const char* label, const ImVec2& size = ImVec2(0, 0));
```

Generated copy:

```cpp
inline bool Button(const char* label, const ImVec2& size = ImVec2(0, 0))
{
    return reinterpret_cast<bool (*)(const char*, const ImVec2&)>(
        distimgui_api_table()->fn_141)(label, size);
}
```

The declaration text is reused verbatim, so **default arguments, const-qualifiers, attributes and
parameter names survive** without the generator re-implementing C++.

## 4. Why the table stores `void*`

The table header has to be included by the generated `imgui.h`, but its entries reference types
that are defined *inside* `imgui.h` — a circular dependency. Storing untyped slots breaks the
cycle: the table needs no Dear ImGui types at all, and each forwarder casts its slot to the exact
function type at the call site, which keeps calls type-checked.

The DLL fills the slots with generated typed wrappers, so no member-function-pointer casts and no
undefined behaviour are involved.

## 5. Special cases

| Case | Handling |
|---|---|
| variadic (`Text`, `TreeNode`, `appendf`, ...) | delegate to the matching `<Name>V`/`<name>v` in the same header with `va_start`/`va_end` |
| methods | wrapper takes `Class*` (or `const Class*`) and calls `self->Name(...)` |
| arrays in parameters (`float v[2]`, `const char* const items[]`) | decayed to a pointer |
| raw function-pointer parameters (`Combo` with a getter) | **skipped** (4 declarations), reported in `coverage.txt` |
| constructors / destructors / operators | **skipped**: a constructor cannot be invoked through a function pointer |
| inline declarations defined later in the header | skipped (the header already provides the body) |
| 121 inline functions with bodies | untouched, no forwarding needed |

## 6. Coverage (measured)

| Metric | Value |
|---|---|
| forwarded declarations | **616** |
| skipped: has a body (inline) | 121 |
| skipped: declared inline, defined later | 2 |
| skipped: raw function-pointer parameter | 4 |
| generated table entries | 616 |

A consumer that calls one of the 4 skipped functions will get a link error — deliberate, visible
and greppable, not a silent misbehaviour.

## 7. ABI check at load

The generated header embeds the ABI hash the facade was built for
(`DISTIMGUI_FACADE_ABI_HASH`). The loader compares it with the hash exported by the library and
refuses to continue on mismatch:

```
distimgui: ABI mismatch
  expected 924dfcdf...
  actual   <other>
```

`--negative-abi` exercises exactly this path in CTest.

## 8. Regenerating

The generator is wired as a CMake custom command and re-runs when `imgui.h` or any `dist/*.h`
changes. Manual run:

```bash
python tools/gen_facade.py --clang-lib C:/msys64/ucrt64/bin \
    --out build/facade --vendor "$DISTIMGUI_IMGUI_DIR" --dist include/dist \
    --abi-hash <abi-hash>
```

Requirements: Python 3 with the `clang` bindings and `libclang.dll` (both present in MSYS2 UCRT64).
Nothing is downloaded: the toolchain that builds the project also generates the facade.

## 9. Limitations

- The facade is C++-only; there is no C API for other languages (not a goal yet).
- Constructors of public types (`ImFontAtlas`, `ImDrawList`, ...) cannot be forwarded, so a host
  cannot construct them itself. In practice hosts obtain them from the library (`GetIO()`,
  `GetDrawData()`), which is the intended usage.
- The generated header must be used instead of the vendored `imgui.h`; mixing them in one TU
  produces duplicate definitions.
- Skipped declarations are listed, not hidden. Growing that list is a defect.
