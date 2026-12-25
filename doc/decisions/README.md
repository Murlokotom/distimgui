# Architecture Decision Records

Every irreversible or contested decision is recorded here as a small, immutable document.
An ADR is never edited after acceptance: a change of mind becomes a new ADR that references
the previous one.

## Rules

- File name: `NNNN-kebab-title.md`, numbering is sequential and never reused.
- One decision per file. The rationale and the alternatives are part of the decision.
- An ADR must state what becomes **forbidden** afterwards, not only what is allowed.
- Code and documentation reference ADRs by number: `see ADR 0003`.

## Template

```markdown
# NNNN. Title

Status: accepted
Date: YYYY-MM-DD

## Context
What forced the decision: measured facts, constraints, measurements with file:line references.

## Decision
What was decided, in one paragraph. Imperative and unambiguous.

## Consequences
What becomes simpler, what becomes harder, and what is now forbidden.

## Alternatives
What else was considered and why it was rejected.
```

## Index

| ADR | Title | Status |
|---|---|---|
| [0001](0001-reference-source-docking-branch.md) | Primary reference source is the docking branch tag | accepted |
| [0002](0002-demo-as-conformance-test.md) | `imgui_demo` is the primary conformance test | accepted |
| [0003](0003-font-modules-via-fontloader.md) | Two font modules selected through `ImFontLoader` | accepted |
| [0004](0004-multiviewport-and-platform-split.md) | Multi-viewport from the start; platform and renderer split | accepted |
| [0005](0005-core-widgets-dll-split.md) | core and widgets cannot be separate DLLs; packaged as `imgui_runtime` | accepted |
| [0006](0006-dynamic-facade-design.md) | Dynamic facade generated from headers with an untyped slot table | accepted |
| [0007](0007-v5-symbol-export-and-bootstrap.md) | V5 needs an explicit symbol export and a two-pass bootstrap | accepted |
| [0008](0008-platform-owns-the-window.md) | The platform module owns the window | accepted |
| [0009](0009-module-loader-helpers.md) | Module loading is a library helper, not application code | accepted |
| [0010](0010-display-module.md) | A display module hides the graphics stack | accepted |
| [0011](0011-static-composition-with-external-plugins.md) | A static composition can still load external modules as DLLs | accepted |
| [0012](0012-widget-call-tunnel.md) | Widgets are callable by name, without knowing their signatures | accepted |
| [0013](0013-module-identity-and-compatibility.md) | Modules carry a stable identity and declare what they support | accepted |
| [0014](0014-vendor-modes-and-integrity.md) | Third-party sources: one mode, one lock, no edits | accepted |
| [0015](0015-cpp-standard-matrix.md) | C++11 is the contract, C++20 is the default build | accepted |
| [0016](0016-vulkan-renderer-and-display.md) | Vulkan is a renderer module and a display module | accepted |
| [0017](0017-sources-are-downloaded.md) | Sources are downloaded, not committed | accepted |
| [0018](0018-isolated-plugins.md) | Isolated plugins share a C ABI and nothing else | accepted |
