# 0022. Plugin tunnel shim mirrors host ImGui layout state

- Status: accepted

## Context

Some upstream widget code reads `ImGui::GetCurrentWindow()->DC.IsSameLine` to decide whether a line is open
(`line_is_open()`/`end_line()`). In IPLUGIN mode the fake `ImGuiWindow` was never updated, so
`end_line()` was skipped: list items merged and heading separators were drawn through the text.

## Decision

The plugin-side UI tunnel shim must mirror layout state that upstream code reads directly:
`DC.IsSameLine` is updated on `SameLine` (true), `Bullet` (true, because Dear ImGui Bullet ends with
SameLine), `NewLine` (false), item-producing calls (false), and reset on window transitions.
The mode-parity test of a layout-sensitive plugin can include the exact geometry hash so
direct and IPLUGIN rendering must match, not only the functional signature.
