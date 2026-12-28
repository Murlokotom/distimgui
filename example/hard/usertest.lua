-- usertest: all functionality of the three widget plugins is created and drawn from this
-- DistImGuiLua script. The host only loads the plugin modules and executes this script each frame.

local editor_sample = [=[#include <cstdio>

// ImGuiColorTextEdit in a distimgui IPLUGIN DLL, driven by DistImGuiLua.
int main()
{
    std::puts("hello from usertest");
    return 0;
}
]=]

local markdown_sample = [=[# distimgui usertest

This document is rendered by the **DistImGuiRichMd** plugin through DistImGuiLua.

## Features

- **Bold**, *italic*, `code`, [links](https://example.com)
- Tables, quotes, Mermaid diagrams, images
- LaTeX math through MicroTeX + FreeType

| Plugin | Mode |
|---|---|
| ColorTextEdit | IPLUGIN |
| VisualNodeSystem | IPLUGIN |
| RichMd | IPLUGIN |

Inline math: $E = mc^2$

$$
\int_0^1 x^2\,dx = \frac{1}{3}
$$

```cpp
int main()
{
    return 0;
}
```
]=]

local folding_sample = [=[**Folding/rich text** rendered with `RenderFolding`.

- nested list item one
- nested list item two

Inline formula: $a^2 + b^2 = c^2$
]=]

local inline_sample = "Inline **markdown** rendered with **Render**: $x^2 + y^2 = z^2$"

usertest_state = usertest_state or {
    ct = nil,
    vns = nil,
    md = nil,
}
local state = usertest_state
state.frames = (state.frames or 0) + 1
local usertest_frames = state.frames

local function find_module(module_id)
    for _, m in pairs(distimgui.modules) do
        if m.module_id == module_id then
            return m
        end
    end
    return nil
end

local function split_lines(text)
    local result = {}
    for line in string.gmatch(text, "[^\n]+") do
        result[#result + 1] = line
    end
    return result
end

local function draw_color_text_edit()
    local ct = find_module("colortextedit")
    if not ct then
        state.ct = nil
        return
    end

    if not state.ct or state.ct.module ~= ct then
        local editor = ct.CreateEditor()
        if not editor or editor < 1 then
            state.ct = nil
            return
        end
        ct.SetText(editor, editor_sample)
        ct.SetLanguage(editor, "C++")
        ct.SetDarkPalette(editor)
        ct.SetShowLineNumbersEnabled(editor, 1)
        ct.SetShowMiniMapEnabled(editor, 1)
        ct.SetShowWhitespacesEnabled(editor, 0)
        ct.SetWordWrapEnabled(editor, 0)
        ct.SetReadOnlyEnabled(editor, 0)
        ct.SetTabSize(editor, 4)
        ct.SetLineSpacing(editor, 1.0)
        ct.AddMarker(editor, 3, 0x40FF40FF, 0x40FF40FF, "Lua marker", "Added by usertest.lua")
        local languages = split_lines(ct.GetLanguageNames())
        local language_index = 0
        for i, name in ipairs(languages) do
            if name == "C++" then
                language_index = i - 1
                break
            end
        end
        state.ct = {
            module = ct,
            editor = editor,
            read_only = false,
            line_numbers = true,
            word_wrap = false,
            minimap = true,
            whitespaces = false,
            marker = true,
            tab_size = 4,
            dark = true,
            languages = languages,
            language_index = language_index,
        }
    end

    local s = state.ct
    imgui.SetNextWindowPos(400, 20, imgui.Cond_FirstUseEver)
    imgui.SetNextWindowSize(590, 420, imgui.Cond_FirstUseEver)
    local open = imgui.Begin("ImGuiColorTextEdit plugin (Lua)")
    if open then
        if imgui.Button("Undo") then ct.Undo(s.editor) end
        imgui.SameLine()
        if imgui.Button("Redo") then ct.Redo(s.editor) end
        imgui.SameLine()
        local ch, ro = imgui.Checkbox("Read-only", s.read_only)
        if ch then
            s.read_only = ro
            ct.SetReadOnlyEnabled(s.editor, ro and 1 or 0)
        end
        imgui.SameLine()
        local ch2, ln = imgui.Checkbox("Line numbers", s.line_numbers)
        if ch2 then
            s.line_numbers = ln
            ct.SetShowLineNumbersEnabled(s.editor, ln and 1 or 0)
        end
        imgui.SameLine()
        local ch3, ww = imgui.Checkbox("Word wrap", s.word_wrap)
        if ch3 then
            s.word_wrap = ww
            ct.SetWordWrapEnabled(s.editor, ww and 1 or 0)
        end
        imgui.SameLine()
        local ch4, mm = imgui.Checkbox("MiniMap", s.minimap)
        if ch4 then
            s.minimap = mm
            ct.SetShowMiniMapEnabled(s.editor, mm and 1 or 0)
        end
        imgui.SameLine()
        local ch5, ws = imgui.Checkbox("Whitespaces", s.whitespaces)
        if ch5 then
            s.whitespaces = ws
            ct.SetShowWhitespacesEnabled(s.editor, ws and 1 or 0)
        end
        imgui.SameLine()
        if imgui.Button("Reset text") then
            ct.SetText(s.editor, editor_sample)
            ct.SetCursor(s.editor, 0, 0)
        end
        imgui.SameLine()
        if imgui.Button("Select all") then ct.SelectAll(s.editor) end
        imgui.SameLine()
        if imgui.Button("Copy") then ct.Copy(s.editor) end
        imgui.SameLine()
        if imgui.Button("Cut") then ct.Cut(s.editor) end
        imgui.SameLine()
        if imgui.Button("Paste") then ct.Paste(s.editor) end
        imgui.SameLine()
        if imgui.Button("Focus") then ct.SetFocus(s.editor) end
        imgui.SameLine()
        if imgui.Button("Scroll 1") then ct.ScrollToLine(s.editor, 1, 1) end
        imgui.SameLine()
        if imgui.Button(s.marker and "Clear markers" or "Add marker") then
            s.marker = not s.marker
            if s.marker then
                ct.AddMarker(s.editor, 3, 0x40FF40FF, 0x40FF40FF, "Lua marker", "Added by usertest.lua")
            else
                ct.ClearMarkers(s.editor)
            end
        end
        imgui.SameLine()
        if imgui.Button("Clear squiggles") then ct.ClearSquiggles(s.editor) end
        imgui.SameLine()
        if imgui.Button(s.tab_size == 4 and "Tab 2" or "Tab 4") then
            s.tab_size = s.tab_size == 4 and 2 or 4
            ct.SetTabSize(s.editor, s.tab_size)
        end
        imgui.SameLine()
        if imgui.Button(s.dark and "Light palette" or "Dark palette") then
            s.dark = not s.dark
            if s.dark then
                ct.SetDarkPalette(s.editor)
            else
                ct.SetLightPalette(s.editor)
            end
        end

        if s.languages and #s.languages > 0 then
            local current = s.languages[s.language_index + 1] or "None"
            if imgui.BeginCombo("Language", current) then
                for i, name in ipairs(s.languages) do
                    local selected = (i == s.language_index + 1)
                    local clicked, new_selected = imgui.Selectable(name, selected, 0, 0, 0)
                    if clicked and not selected then
                        s.language_index = i - 1
                        ct.SetLanguage(s.editor, name)
                    end
                    if selected then imgui.SetItemDefaultFocus() end
                end
                imgui.EndCombo()
            end
            imgui.SameLine()
        end

        imgui.Text(string.format(
            "lines: %d | changes: %d | tab: %d | palette: %d | undo: %s | redo: %s",
            ct.GetLineCount(s.editor),
            ct.GetChangeCount(s.editor),
            ct.GetTabSize(s.editor),
            ct.GetPaletteColorCount(),
            ct.CanUndo(s.editor) ~= 0 and "yes" or "no",
            ct.CanRedo(s.editor) ~= 0 and "yes" or "no"))

        local footer = imgui.GetFrameHeightWithSpacing() + 4
        ct.ShowEditor(s.editor, "source", {0, -footer}, 0, 0)
    end
    imgui.End()
end

local function draw_visual_node_system()
    local vns = find_module("visualnodesystem")
    if not vns then
        state.vns = nil
        return
    end

    if not state.vns or state.vns.module ~= vns then
        local area = vns.CreateArea()
        if not area or area < 1 then
            state.vns = nil
            return
        end
        vns.SetAreaFillingWindow(area, 1)
        vns.SetAreaName(area, "usertest graph (Lua)")
        vns.SetAreaZoom(area, 1.0)
        local source = vns.CreateNode(area, "Source", 90, 100)
        local target = vns.CreateNode(area, "Target", 420, 190)
        if source >= 1 and target >= 1 then
            vns.AddSocket(source, "value", "FLOAT", 1)
            vns.AddSocket(target, "input", "FLOAT", 0)
            vns.Connect(area, source, 0, target, 0)
        end
        vns.AddMenuEntry(area, "Add Lua node", 7)
        state.vns = {
            module = vns,
            area = area,
            zoom = 1.0,
            source = source,
            target = target,
            version = vns.GetVersion(),
        }
    end

    local s = state.vns
    imgui.SetNextWindowPos(400, 460, imgui.Cond_FirstUseEver)
    imgui.SetNextWindowSize(1180, 520, imgui.Cond_FirstUseEver)
    local open = imgui.Begin("VisualNodeSystem plugin (Lua)")
    if open then
        if imgui.Button("Zoom -") then
            s.zoom = math.max(0.25, s.zoom - 0.1)
            vns.SetAreaZoom(s.area, s.zoom)
        end
        imgui.SameLine()
        if imgui.Button("Zoom +") then
            s.zoom = math.min(2.5, s.zoom + 0.1)
            vns.SetAreaZoom(s.area, s.zoom)
        end
        imgui.SameLine()
        if imgui.Button("Center") then vns.CenterViewOnAllElements(s.area) end
        imgui.SameLine()
        if imgui.Button("Unselect") then vns.UnselectAll(s.area) end
        imgui.SameLine()
        if imgui.Button("Clear area") then
            vns.ClearArea(s.area)
            s.source = 0
            s.target = 0
        end
        imgui.SameLine()
        if imgui.Button("Rebuild") then
            vns.ClearArea(s.area)
            s.source = vns.CreateNode(s.area, "Source", 90, 100)
            s.target = vns.CreateNode(s.area, "Target", 420, 190)
            if s.source >= 1 and s.target >= 1 then
                vns.AddSocket(s.source, "value", "FLOAT", 1)
                vns.AddSocket(s.target, "input", "FLOAT", 0)
                vns.Connect(s.area, s.source, 0, s.target, 0)
            end
        end
        imgui.SameLine()
        if imgui.Button("Round style") then
            if s.source >= 1 then vns.SetNodeStyle(s.source, 1) end
            if s.target >= 1 then vns.SetNodeStyle(s.target, 1) end
        end
        imgui.SameLine()
        if imgui.Button("Default style") then
            if s.source >= 1 then vns.SetNodeStyle(s.source, 0) end
            if s.target >= 1 then vns.SetNodeStyle(s.target, 0) end
        end
        imgui.SameLine()
        if imgui.Button("JSON") then
            local json = vns.GetAreaJson(s.area)
            if json and #json > 0 then
                state.vns.json = json
            end
        end

        imgui.Text(string.format(
            "nodes: %d | connections: %d | changes: %d | zoom: %.1f | version: %s",
            vns.GetNodeCount(s.area),
            vns.GetConnectionCount(s.area),
            vns.GetChangeCount(s.area),
            s.zoom,
            s.version))

        local click = vns.TakeMenuClick(s.area)
        if click ~= 0 then
            local node = vns.CreateNode(s.area, "Lua node " .. tostring(click), 250, 260)
            if node >= 1 then vns.AddSocket(node, "in", "FLOAT", 0) end
        end
        if not vns.ShowArea(s.area) then
            imgui.TextUnformatted("ShowArea failed")
        end
    end
    imgui.End()
end

local function draw_rich_md()
    local md = find_module("richmd")
    if not md then
        state.md = nil
        return
    end

    if not state.md or state.md.module ~= md then
        -- ContextFlag_WithLatex | ContextFlag_FoldableHeadings = 128 | 1
        local context = md.CreateContextEx(129)
        if not context or context < 1 then
            state.md = nil
            return
        end
        md.SetFoldableHeadings(context, 1)
        md.SetSelectableTextDefault(context, 1)
        state.md = {
            module = md,
            context = context,
            foldable = true,
            selectable = true,
            mode = "document",
            version = md.GetVersion(),
        }
    end

    local s = state.md
    imgui.SetNextWindowPos(1000, 20, imgui.Cond_FirstUseEver)
    imgui.SetNextWindowSize(580, 420, imgui.Cond_FirstUseEver)
    local open = imgui.Begin("DistImGuiRichMd plugin (Lua)")
    if open then
        local ch, fold = imgui.Checkbox("Foldable headings", s.foldable)
        if ch then
            s.foldable = fold
            md.SetFoldableHeadings(s.context, fold and 1 or 0)
        end
        imgui.SameLine()
        local ch2, sel = imgui.Checkbox("Selectable text", s.selectable)
        if ch2 then
            s.selectable = sel
            md.SetSelectableTextDefault(s.context, sel and 1 or 0)
        end
        imgui.SameLine()
        if imgui.Button("Top") then md.ScrollToHeading(s.context, "distimgui usertest") end
        imgui.SameLine()
        if imgui.Button("Document") then s.mode = "document" end
        imgui.SameLine()
        if imgui.Button("Inline") then s.mode = "inline" end
        imgui.SameLine()
        if imgui.Button("Raw") then s.mode = "raw" end
        imgui.SameLine()
        if imgui.Button("Folding") then s.mode = "folding" end

        imgui.Text(string.format(
            "headings: %d | latex: %s | version: %s | mode: %s",
            md.GetHeadingCount(s.context),
            md.HasLatex(s.context) ~= 0 and "yes" or "no",
            s.version,
            s.mode))

        if s.mode == "inline" then
            md.Render(s.context, inline_sample)
        elseif s.mode == "raw" then
            md.RenderRaw(s.context, inline_sample)
        elseif s.mode == "folding" then
            md.RenderFolding(s.context, "##usertest_fold", folding_sample, 0)
        else
            md.RenderDocument(s.context, "##usertest_doc", markdown_sample)
        end
    end
    imgui.End()
end

draw_color_text_edit()
draw_visual_node_system()
draw_rich_md()
