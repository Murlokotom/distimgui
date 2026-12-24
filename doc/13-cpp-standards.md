# 13. C++ standards

The public contract requires **C++11**; the default build standard is **C++20**. See
[ADR 0015](decisions/0015-cpp-standard-matrix.md).

## 1. What is required where

| Layer | Requirement |
|---|---|
| `include/dist/*.h`, `include/tunnel/*.h`, `include/loader/*.h`, `include/custom/*.h` | C99 / C++11 — no C++ standard library, no `constexpr` helpers |
| Dear ImGui, ImPlot, ImPlot3D | C++11 (upstream requirement) |
| module implementation, apps, tests | `DISTIMGUI_CXX_STANDARD`, default 20 |

`distimgui_add_module` sets `target_compile_features(... PUBLIC cxx_std_11)` and
`CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}`. The interface floor never propagates the build choice to a
consumer.

## 2. Selecting a standard

```bash
cmake --preset mingw-debug            # 20 (default)
cmake --preset mingw-debug-std17      # DISTIMGUI_CXX_STANDARD=17
cmake --preset mingw-debug-std11      # DISTIMGUI_CXX_STANDARD=11
```

The value is part of the ABI profile and of `distimgui_module_info.cxx_standard`, so a mixed
composition is visible:

```
$ dist_imgui_module_identities
module id                        version   std  imgui   compat
distimgui.core                   0.1.0     17   19310   ok
```

## 3. Measured matrix

GCC 16.2.0, `mingw-debug` layout (V3 static), same sources:

| `DISTIMGUI_CXX_STANDARD` | Build | CTest | Golden hashes | Identity reports |
|---|---|---|---|---|
| 11 | ok | 12/12 | identical to 20 | `std=11` |
| 17 | ok | 12/12 | identical to 20 | `std=17` |
| 20 | ok | 12/12 | reference | `std=20` |

"Identical golden hashes" is the important column: the standard must not change a single vertex.

## 4. Guarding the floor

`tests/header_contract` is compiled with `CXX_STANDARD 11` regardless of the build standard. It
includes every published header and asserts:

```cpp
static_assert(sizeof(distimgui_arg) == 4 * sizeof(uint32_t) + sizeof(void*));
#if __cplusplus < 201103L
#error "the distributed_imgui public contract requires C++11"
#endif
```

A C++14/17/20 construct in a public header therefore breaks the floor configuration, not a user's
build.

## 5. Rules

1. No `auto` return type deduction, generic lambdas, `std::optional`, `if constexpr`, structured
   bindings or designated initializers in public headers.
2. Module implementation code may use the build standard fully; it is not part of the contract.
3. A new public header must be added to `tests/header_contract/main.cpp`.
