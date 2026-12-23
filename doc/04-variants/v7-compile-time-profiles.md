# V7 — compile-time profiles

Status: implemented (stage S6)

Practical instructions (flags, artifacts, consumer recipes): [../10-build-variants-guide.md](../10-build-variants-guide.md).

One library, features switched by compile-time defines. The cheapest form of modularity — no binary
boundaries, no loaders, no ABI machinery — and often the right answer when the goal is "ship less
code" rather than "replace pieces at run time".

## 1. Profiles

| Profile | Defines / composition | Use |
|---|---|---|
| `full` (default) | everything, obsolete API kept | development, golden demo |
| `minimal` | `IMGUI_DISABLE_OBSOLETE_FUNCTIONS`, demo module excluded | shipping builds |

```bash
cmake --preset mingw-debug-v7          # DISTIMGUI_PROFILE=minimal
```

The switch is applied as a **PUBLIC** compile definition, because it changes the header surface:
consumers and the library must agree, and it is part of the ABI hash inputs.

## 2. Verification (measured)

The golden demo cannot run in the minimal profile by construction: the demo module is not built and
the obsolete entry points do not exist. The profile is therefore validated by
`tests/profile_smoke`:

| Check | Result |
|---|---|
| library links without the demo module | yes |
| obsolete API really disabled | compile-time check passes (`IMGUI_DISABLE_OBSOLETE_FUNCTIONS` visible to the consumer) |
| real geometry produced | 4 frames, non-zero vertices and draw lists |
| library size (Debug, `libimgui_core.a`) | full 4 546 008 → minimal 4 512 024 bytes |

The size difference is small in Debug because symbols dominate; the structural win is that the demo
module (≈970 KB of code in V4) is not part of the composition at all.

## 3. Relation to the other variants

- Every variant can take the profile defines on top; V7 simply makes it the only axis.
- It is the only variant that needs no test of its own beyond a smoke test, because there is no
  boundary to get wrong.
- Like V3 it duplicates the library per executable; unlike V3 it can drop whole features.

## 4. Limitations

- The profile is fixed at build time; two profiles need two builds.
- Dropping the obsolete API is an ABI-visible change: modules built with different profiles must not
  be mixed (the ABI hash covers it).
- The demo is excluded, so the project's primary test cannot cover this profile — which is why the
  smoke test asserts geometry instead of hashes.
