"""Generate the trusted-plugin Dear ImGui function table and ABI probe.

A trusted plugin compiles the host's exact copies of imgui.h / imgui_internal.h, but links no
Dear ImGui or distimgui library. Every IMGUI_API function (free function, global helper, method,
constructor or destructor declared in those headers) is implemented in the plugin by a generated
forwarder that calls the host through one versioned table of C++ function pointers. Variadic
functions call their non-variadic *V companion, which is itself a forwarded function.

The same script emits the ABI probe compiled into both the host and the plugin. The probe records
structure sizes, field offsets, the Dear ImGui version, compile-time imconfig switches and compiler
family; the loader compares the plugin's probe with the host's before calling plugin init().

Outputs in <out>:
  distimgui_imgui_abi.h                 C descriptor shared by host and plugin
  distimgui_imgui_abi_probe.cpp         ABI probe compiled into both sides
  distimgui_imgui_function_table.h      function pointer table layout
  distimgui_imgui_host_table.cpp        host table initializer + method/ctor thunks
  distimgui_imgui_plugin_forwarders.cpp plugin-side forwarders
  distimgui_trusted_imgui.hpp           plugin-side bind helper header
"""

import argparse
import os
import sys

from clang import cindex

IGNORED_PARENTS = {cindex.CursorKind.STRUCT_DECL, cindex.CursorKind.CLASS_DECL}

# Field names are checked when both sides compile the probe. Keep this list broad enough to catch
# any layout change that could make inline header code read the wrong memory.
SIZE_TYPES = [
    "ImVec2", "ImVec4", "ImDrawVert", "ImDrawIdx", "ImDrawCmd", "ImDrawList", "ImDrawData",
    "ImTextureData", "ImTextureRef", "ImGuiStyle", "ImGuiIO", "ImGuiContext", "ImGuiWindow",
    "ImGuiPlatformIO", "ImFontAtlas", "ImFont", "ImFontBaked", "ImGuiTable", "ImGuiTableSortSpecs",
    "ImGuiViewport", "ImGuiStoragePair", "ImGuiKeyData", "ImGuiListClipper", "ImGuiTextBuffer",
    "ImGuiTextFilter", "ImGuiDockNode", "ImGuiTabBar", "ImGuiInputTextState", "ImGuiWindowTempData",
    "ImGuiMenuColumns", "ImGuiInputTextCallbackData", "ImGuiPayload", "ImGuiSizeCallbackData",
    "ImGuiWindowClass", "ImGuiTableColumnSortSpecs", "ImGuiViewport",
]

OFFSET_FIELDS = [
    ("ImGuiIO", ["DisplaySize", "DeltaTime", "IniFilename", "Fonts", "FontGlobalScale",
                 "ConfigFlags", "BackendLanguageUserData", "BackendRendererUserData",
                 "BackendPlatformUserData", "BackendRendererName", "MousePos", "MouseDown",
                 "MouseWheel", "InputQueueCharacters", "WantCaptureMouse"]),
    ("ImGuiStyle", ["Alpha", "WindowPadding", "WindowRounding", "WindowBorderSize", "FramePadding",
                    "FrameRounding", "ItemSpacing", "ItemInnerSpacing", "CellPadding", "Colors",
                    "FontSizeBase", "TabRounding", "ScrollbarSize"]),
    ("ImGuiContext", ["IO", "Style", "FontAtlases", "Font", "Windows", "CurrentWindow", "CurrentTable",
                      "CurrentTabBar", "Viewports", "PlatformIO", "CurrentViewport",
                      "MouseLastValidPos", "LastActiveId", "NavId", "ActiveId", "HoveredId",
                      "CurrentFocusScopeId"]),
    ("ImGuiWindow", ["Name", "ID", "Pos", "Size", "DC", "DrawList", "ParentWindow", "RootWindow",
                     "Flags", "Viewport", "Active", "Hidden", "SkipItems", "Appearing", "Scroll",
                     "ScrollMax", "ScrollTarget", "InnerRect", "OuterRectClipped", "WorkRect",
                     "ContentRegionRect"]),
    ("ImDrawList", ["VtxBuffer", "IdxBuffer", "CmdBuffer", "Flags", "_CmdHeader", "_VtxWritePtr",
                    "_IdxWritePtr", "_Data", "_OwnerName"]),
    ("ImDrawData", ["Valid", "TotalIdxCount", "TotalVtxCount", "CmdLists", "Textures", "DisplayPos",
                    "DisplaySize", "FramebufferScale", "OwnerViewport"]),
    ("ImTextureData", ["Status", "BackendUserData", "TexID", "Format", "Width", "Height",
                       "BytesPerPixel", "Pixels", "UsedRect", "UpdateRect", "Updates",
                       "UnusedFrames", "RefCount", "UseColors", "WantDestroyNextFrame"]),
    ("ImFontAtlas", ["TexRef", "TexData", "TexList", "Fonts", "Locked", "TexDesiredFormat", "TexGlyphPadding",
                     "RendererHasTextures", "FontLoaderFlags"]),
    ("ImGuiPlatformIO", ["Platform_GetClipboardTextFn", "Platform_SetClipboardTextFn",
                         "Platform_ClipboardUserData", "Renderer_RenderState", "Textures"]),
    ("ImGuiViewport", ["ID", "Flags", "Pos", "Size", "WorkPos", "WorkSize", "DrawData",
                       "RendererUserData", "PlatformUserData"]),
    ("ImGuiTable", ["ID", "Columns", "Flags", "OuterWindow", "InnerWindow", "SortSpecs",
                    "RowCellData"]),
]

IMCONFIG_SWITCHES = [
    "IMGUI_DISABLE_OBSOLETE_FUNCTIONS", "IMGUI_DISABLE_OBSOLETE_KEYIO",
    "IMGUI_DISABLE_DEBUG_TOOLS", "IMGUI_DISABLE_DEMO_WINDOWS", "IMGUI_DISABLE_METRICS_WINDOW",
    "IMGUI_DISABLE_WIN32_FUNCTIONS", "IMGUI_USE_WCHAR32", "IMGUI_ENABLE_FREETYPE",
    "IMGUI_ENABLE_STB_TRUETYPE", "IMGUI_DEFINE_MATH_OPERATORS", "IMGUI_DISABLE_DEFAULT_ALLOCATORS",
]


class Decl:
    def __init__(self):
        self.kind = None
        self.parent_ns = ""
        self.cls = ""
        self.name = ""
        self.ret = ""
        self.is_const = False
        self.is_variadic = False
        self.params = []  # (declaration text, argument name, type text)
        self.slot = ""
        self.variant = None


def token_text(tokens):
    return " ".join(tokens)


def split_params(tokens):
    """Split tokens inside the function parentheses into top-level comma chunks."""
    chunks = []
    current = []
    depth = 0
    for token in tokens:
        if token in "([{":
            depth += 1
        elif token in ")]}":
            depth -= 1
        if token == "," and depth == 0:
            chunks.append(current)
            current = []
        else:
            current.append(token)
    if current:
        chunks.append(current)
    return chunks


def parse_cursor(cursor, header_text):
    tokens = [token.spelling for token in cursor.get_tokens()]
    if not tokens:
        return None
    try:
        open_index = tokens.index("(")
    except ValueError:
        return None
    # The function name is the token immediately before the opening parenthesis. In a destructor
    # libclang exposes "~" as a separate token before the class name on some versions.
    name_index = open_index - 1
    if name_index > 0 and tokens[name_index - 1] == "~":
        name_index -= 1
    depth = 0
    close_index = None
    for index in range(open_index, len(tokens)):
        if tokens[index] == "(":
            depth += 1
        elif tokens[index] == ")":
            depth -= 1
            if depth == 0:
                close_index = index
                break
    if close_index is None:
        return None
    tail = tokens[close_index + 1:]
    decl = Decl()
    decl.kind = cursor.kind
    parent = cursor.semantic_parent
    if cursor.kind == cindex.CursorKind.CXX_METHOD or cursor.kind in (
        cindex.CursorKind.CONSTRUCTOR, cindex.CursorKind.DESTRUCTOR
    ):
        decl.cls = parent.spelling if parent is not None else ""
    elif parent is not None and parent.kind == cindex.CursorKind.NAMESPACE:
        decl.parent_ns = parent.spelling
    decl.name = cursor.spelling
    decl.ret = "" if cursor.kind in (cindex.CursorKind.CONSTRUCTOR, cindex.CursorKind.DESTRUCTOR) else cursor.result_type.spelling
    decl.is_const = "const" in tail
    param_tokens = tokens[open_index + 1:close_index]
    if "..." in param_tokens:
        decl.is_variadic = True
        ellipsis = param_tokens.index("...")
        # The variadic marker is the last parameter; remove it and remember it.
        param_tokens = param_tokens[:ellipsis] + param_tokens[ellipsis + 1:]
        # If the comma before ... is left as an empty final chunk, split_params drops it.
    arguments = list(cursor.get_arguments())
    chunks = split_params(param_tokens)
    for index, chunk in enumerate(chunks):
        if not chunk or chunk == ["void"]:
            continue
        # Drop a default argument: everything from the first top-level '='.
        depth = 0
        cut = len(chunk)
        for position, token in enumerate(chunk):
            if token in "([{":
                depth += 1
            elif token in ")]}":
                depth -= 1
            elif token == "=" and depth == 0:
                cut = position
                break
        chunk = chunk[:cut]
        if not chunk:
            continue
        arg_name = ""
        arg_type = ""
        if index < len(arguments):
            arg_name = arguments[index].spelling or ""
            arg_type = arguments[index].type.spelling
        if not arg_name:
            # Fallback for an unnamed parameter: synthesize a name for the definition.
            arg_name = "arg%d" % index
            chunk = chunk + [arg_name]
        decl.params.append((token_text(chunk), arg_name, arg_type))
    return decl


def collect_declarations(args):
    vendor = os.path.abspath(args.vendor)
    translation_unit = os.path.join(args.out, "_trusted_tu.cpp")
    os.makedirs(args.out, exist_ok=True)
    with open(translation_unit, "w", encoding="utf-8") as handle:
        handle.write('#include "imgui.h"\n#include "imgui_internal.h"\n')
    parse_args = [
        "-std=c++20",
        "-DIMGUI_API=",
        '-DIMGUI_USER_CONFIG="distimgui_imconfig.h"',
        "-I",
        vendor,
        "-I",
        args.imconfig_dir,
    ]
    tu = cindex.Index.create().parse(translation_unit, args=parse_args)
    os.remove(translation_unit)
    headers = {"imgui.h", "imgui_internal.h"}
    defined = set()
    for cursor in tu.cursor.walk_preorder():
        if cursor.kind not in (cindex.CursorKind.FUNCTION_DECL, cindex.CursorKind.CXX_METHOD,
                               cindex.CursorKind.CONSTRUCTOR, cindex.CursorKind.DESTRUCTOR):
            continue
        location = cursor.location.file
        if location is None or os.path.basename(location.name) not in headers or not cursor.is_definition():
            continue
        parent = cursor.semantic_parent
        cls = parent.spelling if parent is not None and parent.kind in IGNORED_PARENTS else ""
        defined.add((cursor.kind, cls, cursor.spelling, cursor.type.spelling))
    seen = set()
    declarations = []
    debug_tools_disabled = False
    with open(os.path.join(args.imconfig_dir, "distimgui_imconfig.h"), "r", encoding="utf-8") as handle:
        for line in handle:
            if line.strip() == "#define IMGUI_DISABLE_DEBUG_TOOLS":
                debug_tools_disabled = True
    for cursor in tu.cursor.walk_preorder():
        if cursor.kind not in (
            cindex.CursorKind.FUNCTION_DECL, cindex.CursorKind.CXX_METHOD,
            cindex.CursorKind.CONSTRUCTOR, cindex.CursorKind.DESTRUCTOR,
        ):
            continue
        location = cursor.location.file
        if location is None or os.path.basename(location.name) not in headers:
            continue
        if cursor.is_definition():
            continue
        parent = cursor.semantic_parent
        if cursor.kind == cindex.CursorKind.FUNCTION_DECL:
            if parent is not None and parent.kind in IGNORED_PARENTS:
                continue
            if parent is not None and parent.kind == cindex.CursorKind.NAMESPACE and parent.spelling not in ("", "ImGui"):
                continue
        if cursor.kind in (cindex.CursorKind.CXX_METHOD, cindex.CursorKind.CONSTRUCTOR, cindex.CursorKind.DESTRUCTOR):
            if parent is None or parent.kind not in IGNORED_PARENTS:
                continue
            if (cursor.kind, parent.spelling, cursor.spelling, cursor.type.spelling) in defined:
                continue
        if debug_tools_disabled and (cursor.spelling.startswith("Debug") or cursor.spelling == "ImFontAtlasDebugLogTextureRequests"):
            continue
        decl = parse_cursor(cursor, "")
        if decl is None or not decl.name:
            continue
        if decl.kind in (cindex.CursorKind.CONSTRUCTOR, cindex.CursorKind.DESTRUCTOR):
            decl.name = parent.spelling if decl.kind == cindex.CursorKind.CONSTRUCTOR else "~" + parent.spelling
        key = (decl.kind, decl.cls, decl.parent_ns, decl.name, decl.ret, decl.is_const,
               tuple(p[0] for p in decl.params), decl.is_variadic)
        if key in seen:
            continue
        seen.add(key)
        declarations.append(decl)
    # Sort deterministically by source category and signature.
    declarations.sort(key=lambda d: (
        0 if d.kind == cindex.CursorKind.FUNCTION_DECL else 1,
        d.parent_ns, d.cls, d.name, d.is_const, tuple(p[0] for p in d.params), d.is_variadic,
    ))
    return declarations


def qualified_name(decl):
    if decl.kind == cindex.CursorKind.FUNCTION_DECL:
        return ("ImGui::" if decl.parent_ns == "ImGui" else "") + decl.name
    return decl.cls + "::" + decl.name


def param_signature(decl):
    return ", ".join(type_text for _text, _name, type_text in decl.params)


def strip_param_name(text):
    # The declaration text has the form "type [name]" or "type name [N]" or "type (*name)(...)".
    # Removing the last identifier works for the plain scalar/pointer/reference parameters used by
    # Dear ImGui; array parameters keep their brackets.
    tokens = text.split(" ")
    if any(t in ("(", "*") for t in tokens) and "[" not in tokens:
        # Function pointer or similar; keep as written minus a leading name if we can identify it.
        pass
    for index in range(len(tokens) - 1, -1, -1):
        token = tokens[index]
        if token in ("*", "&", "const", "volatile") or token.startswith("["):
            continue
        if token.replace("_", "a").isalnum():
            # Array declarator: name followed by [N]; remove just the name.
            if index + 1 < len(tokens) and tokens[index + 1].startswith("["):
                return " ".join(tokens[:index] + tokens[index + 1:])
            return " ".join(tokens[:index] + tokens[index + 1:])
        break
    return text


def arg_names(decl):
    return [name for _text, name, _type in decl.params if name]


def assign_slots(declarations):
    count = 0
    by_key = {}
    for decl in declarations:
        by_key[(decl.kind, decl.cls, decl.parent_ns, decl.name, tuple(p[0] for p in decl.params), decl.is_variadic)] = decl
    for decl in declarations:
        if decl.is_variadic:
            continue
        decl.slot = "f%d" % count
        count += 1
    # Resolve variadic companions after all non-variadic slots exist.
    for decl in declarations:
        if not decl.is_variadic:
            continue
        candidates = [decl.name + "V"]
        if decl.name.endswith("f"):
            candidates.append(decl.name + "v")
        found = None
        for candidate in candidates:
            for other in declarations:
                if other.is_variadic or other.kind != decl.kind or other.cls != decl.cls or other.parent_ns != decl.parent_ns:
                    continue
                if other.name == candidate and [p[0] for p in other.params[:len(decl.params)]] == [p[0] for p in decl.params] and len(other.params) == len(decl.params) + 1:
                    found = other
                    break
            if found is not None:
                break
        decl.variant = found
    return count


def emit_abi_header(path, imgui_version):
    text = '''#pragma once

/* GENERATED by tools/gen_trusted_imgui.py - do not edit.
 *
 * ABI probe shared by the host and a trusted Dear ImGui plugin (ADR 0023). The plugin compiles the
 * same probe against its own copies of imgui.h / imgui_internal.h and exports the resulting
 * descriptor; the loader compares every size, offset, compile-time switch and compiler family
 * before calling the plugin's init(). */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define DISTIMGUI_GENERATED_IMGUI_VERSION %dU

#define DISTIMGUI_IMGUI_ABI_VERSION 1u
#define DISTIMGUI_IMGUI_COMPILER_UNKNOWN 0u
#define DISTIMGUI_IMGUI_COMPILER_GCC 1u
#define DISTIMGUI_IMGUI_COMPILER_CLANG 2u

    typedef struct distimgui_imgui_abi_entry
    {
        const char* name;
        uint64_t value;
    } distimgui_imgui_abi_entry;

    typedef struct distimgui_imgui_abi
    {
        uint32_t struct_size;
        uint32_t abi_version;
        uint32_t imgui_version;
        uint32_t pointer_size;
        uint32_t compiler_family; /* DISTIMGUI_IMGUI_COMPILER_* */
        uint32_t cxx_standard;
        uint32_t size_count;
        uint32_t offset_count;
        const distimgui_imgui_abi_entry* sizes;
        const distimgui_imgui_abi_entry* offsets;
        uint64_t layout_hash;
        uint64_t imconfig_hash;
        const char* compiler;
    } distimgui_imgui_abi;

    /* Defined by distimgui_imgui_abi_probe.cpp compiled into the host and into the plugin. */
    const distimgui_imgui_abi* distimgui_imgui_abi_descriptor(void);

#ifdef __cplusplus
}
#endif
''' % imgui_version
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)


def emit_abi_probe(path):
    lines = []
    lines.append("// GENERATED by tools/gen_trusted_imgui.py - do not edit.\n")
    lines.append('#include "imgui.h"\n#include "imgui_internal.h"\n')
    lines.append('#include "host/distimgui_imgui_abi.h"\n\n')
    lines.append("#include <cstddef>\n#include <cstdint>\n\n")
    lines.append("namespace\n{\n")
    lines.append("uint64_t Mix(uint64_t hash, uint64_t value)\n{\n")
    lines.append("    for (int i = 0; i < 8; i++)\n    {\n        hash ^= (value >> (i * 8)) & 0xFFu;\n        hash *= 1099511628211ull;\n    }\n    return hash;\n}\n")
    lines.append("uint64_t MixText(uint64_t hash, const char* text)\n{\n")
    lines.append("    while (text != nullptr && *text != '\\0')\n    {\n        hash ^= static_cast<unsigned char>(*text++);\n        hash *= 1099511628211ull;\n    }\n    return hash;\n}\n")
    lines.append("const distimgui_imgui_abi_entry kSizes[] = {\n")
    for type_name in SIZE_TYPES:
        lines.append('    {"%s", static_cast<uint64_t>(sizeof(%s))},\n' % (type_name, type_name))
    lines.append("};\n")
    lines.append("const distimgui_imgui_abi_entry kOffsets[] = {\n")
    for type_name, fields in OFFSET_FIELDS:
        for field in fields:
            lines.append('    {"%s::%s", static_cast<uint64_t>(offsetof(%s, %s))},\n' % (type_name, field, type_name, field))
    lines.append("};\n")
    lines.append("uint64_t LayoutHash()\n{\n    uint64_t hash = 1469598103934665603ull;\n")
    lines.append("    for (const distimgui_imgui_abi_entry& entry : kSizes) { hash = Mix(hash, entry.value); hash = MixText(hash, entry.name); }\n")
    lines.append("    for (const distimgui_imgui_abi_entry& entry : kOffsets) { hash = Mix(hash, entry.value); hash = MixText(hash, entry.name); }\n")
    lines.append("    return hash;\n}\n")
    lines.append("uint64_t ImconfigHash()\n{\n    uint64_t hash = 1469598103934665603ull;\n")
    for name in IMCONFIG_SWITCHES:
        lines.append("#if defined(%s)\n    hash = Mix(hash, 1);\n#else\n    hash = Mix(hash, 0);\n#endif\n    hash = MixText(hash, \"%s\");\n" % (name, name))
    lines.append("    return hash;\n}\n")
    lines.append("uint32_t CompilerFamily()\n{\n#if defined(__clang__)\n    return DISTIMGUI_IMGUI_COMPILER_CLANG;\n#elif defined(__GNUC__)\n    return DISTIMGUI_IMGUI_COMPILER_GCC;\n#else\n    return DISTIMGUI_IMGUI_COMPILER_UNKNOWN;\n#endif\n}\n")
    lines.append("const char* CompilerName()\n{\n#if defined(__clang__)\n    return \"clang \" __clang_version__;\n#elif defined(__GNUC__)\n    return \"gcc \" __VERSION__;\n#else\n    return \"unknown\";\n#endif\n}\n")
    lines.append("}  // namespace\n\n")
    lines.append('extern "C" const distimgui_imgui_abi* distimgui_imgui_abi_descriptor(void)\n{\n')
    lines.append("    static const distimgui_imgui_abi descriptor = {\n")
    lines.append("        sizeof(distimgui_imgui_abi),\n        DISTIMGUI_IMGUI_ABI_VERSION,\n        IMGUI_VERSION_NUM,\n        sizeof(void*),\n        CompilerFamily(),\n        __cplusplus,\n        static_cast<uint32_t>(sizeof(kSizes) / sizeof(kSizes[0])),\n        static_cast<uint32_t>(sizeof(kOffsets) / sizeof(kOffsets[0])),\n        kSizes,\n        kOffsets,\n        LayoutHash(),\n        ImconfigHash(),\n        CompilerName(),\n    };\n    return &descriptor;\n}\n")
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("".join(lines))


def table_field(decl):
    params = []
    if decl.kind != cindex.CursorKind.FUNCTION_DECL:
        if decl.is_const:
            params.append("const %s*" % decl.cls)
        else:
            params.append("%s*" % decl.cls)
    params.append(param_signature(decl))
    joined = ", ".join(p for p in params if p)
    ret = "void" if decl.kind in (cindex.CursorKind.CONSTRUCTOR, cindex.CursorKind.DESTRUCTOR) else decl.ret
    return "%s (*%s)(%s)" % (ret, decl.slot, joined)


def emit_table_header(path, declarations):
    lines = ["#pragma once\n",
             "/* GENERATED by tools/gen_trusted_imgui.py - do not edit. */\n\n",
             '#include "imgui.h"\n#include "imgui_internal.h"\n\n#include <stdint.h>\n\n',
             "#define DISTIMGUI_IMGUI_FUNCTION_TABLE_VERSION 1u\n\n",
             "struct distimgui_imgui_function_table\n{\n",
             "    uint32_t struct_size;\n    uint32_t version;\n"]
    for decl in declarations:
        if decl.is_variadic:
            continue
        lines.append("    /* %s */\n    %s;\n" % (qualified_name(decl), table_field(decl)))
    lines.append("};\n\n")
    lines.append("/* Host side: returns the table filled with the host's real Dear ImGui functions. */\n")
    lines.append("const distimgui_imgui_function_table* distimgui_host_imgui_function_table(void);\n")
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("".join(lines))


def call_args(decl):
    names = arg_names(decl)
    if decl.kind == cindex.CursorKind.FUNCTION_DECL:
        return ", ".join(names)
    return ", ".join(["self"] + names)


def emit_host_table(path, declarations):
    lines = ["// GENERATED by tools/gen_trusted_imgui.py - do not edit.\n",
             '#include "host/distimgui_imgui_function_table.h"\n\n#include <cstring>\n#include <new>\n\n',
             "namespace\n{\n"]
    thunks = []
    for decl in declarations:
        if decl.is_variadic or not decl.cls:
            continue
        params = []
        if decl.is_const:
            params.append("const %s* self" % decl.cls)
        else:
            params.append("%s* self" % decl.cls)
        for text, name, _type in decl.params:
            params.append(text)
        # Ensure every parameter has a usable name in the thunk.
        fixed_params = []
        for index, text in enumerate(params):
            fixed_params.append(text)
        join_params = ", ".join(fixed_params)
        thunk = "thunk_%s" % decl.slot
        if decl.kind == cindex.CursorKind.CONSTRUCTOR:
            args = ", ".join(arg_names(decl))
            lines.append("void %s(%s)\n{\n    ::new (static_cast<void*>(self)) %s(%s);\n}\n" % (thunk, join_params, decl.cls, args))
        elif decl.kind == cindex.CursorKind.DESTRUCTOR:
            # Plugin destructors have compiler-generated member destructors after the body; zero the
            # storage after the host destructor so those member destructors see an empty object.
            lines.append("void %s(%s)\n{\n    self->~%s();\n    std::memset(static_cast<void*>(self), 0, sizeof(%s));\n}\n" % (thunk, join_params, decl.cls, decl.cls))
        else:
            args = arg_names(decl)
            call = "self->%s(%s)" % (decl.name, ", ".join(args))
            if decl.ret == "void":
                lines.append("void %s(%s)\n{\n    %s;\n}\n" % (thunk, join_params, call))
            else:
                lines.append("%s %s(%s)\n{\n    return %s;\n}\n" % (decl.ret, thunk, join_params, call))
        thunks.append((decl, thunk))
    lines.append("}  // namespace\n\n")
    lines.append("const distimgui_imgui_function_table* distimgui_host_imgui_function_table(void)\n{\n")
    lines.append("    static distimgui_imgui_function_table table = {};\n")
    lines.append("    if (table.version != 0u)\n    {\n        return &table;\n    }\n")
    lines.append("    table.struct_size = sizeof(table);\n    table.version = DISTIMGUI_IMGUI_FUNCTION_TABLE_VERSION;\n")
    thunk_map = {id(decl): thunk for decl, thunk in thunks}
    for decl in declarations:
        if decl.is_variadic:
            continue
        if decl.cls:
            lines.append("    table.%s = &%s;\n" % (decl.slot, thunk_map[id(decl)]))
        else:
            qualified = qualified_name(decl)
            prefix = "::" if decl.parent_ns != "ImGui" else "::"
            lines.append("    table.%s = &%s%s;\n" % (decl.slot, prefix, qualified))
    lines.append("    return &table;\n}\n")
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("".join(lines))


def emit_plugin_forwarders(path, declarations):
    lines = ["// GENERATED by tools/gen_trusted_imgui.py - do not edit.\n",
             '#include "host/distimgui_imgui_function_table.h"\n#include "host/distimgui_imgui_abi.h"\n#include "host/distimgui_host.h"\n\n',
             "#include <cstdarg>\n\n",
             "ImGuiContext* GImGui = nullptr;\n",
             "char ImGuiTextBuffer::EmptyString[1] = { 0 };\n\n",
             "namespace\n{\n    const distimgui_imgui_function_table* g_table = nullptr;\n}\n\n",
             "namespace ImGui\n{\n"]
    # Free functions in namespace ImGui are defined inside the namespace; methods and global helpers
    # are defined at global scope below.
    for decl in declarations:
        if decl.kind != cindex.CursorKind.FUNCTION_DECL or decl.parent_ns != "ImGui":
            continue
        if decl.is_variadic:
            lines.append(emit_variadic_definition(decl, in_class=False, in_namespace=True))
        else:
            lines.append(emit_forwarder_definition(decl, in_namespace=True))
    lines.append("}  // namespace ImGui\n\n")
    for decl in declarations:
        if decl.kind == cindex.CursorKind.FUNCTION_DECL:
            continue
        if decl.is_variadic:
            lines.append(emit_variadic_definition(decl, in_class=True, in_namespace=False))
        else:
            lines.append(emit_forwarder_definition(decl, in_namespace=False))
    for decl in declarations:
        if decl.kind != cindex.CursorKind.FUNCTION_DECL or decl.parent_ns == "ImGui":
            continue
        if decl.is_variadic:
            lines.append(emit_variadic_definition(decl, in_class=False, in_namespace=False))
        else:
            lines.append(emit_forwarder_definition(decl, in_namespace=False))
    lines.append('''
extern "C" int distimgui_trusted_imgui_bind(const distimgui_host_services* host, const char** out_reason);

extern "C" int distimgui_trusted_imgui_bind(const distimgui_host_services* host, const char** out_reason)
{
    if (out_reason != nullptr)
    {
        *out_reason = "";
    }
    if (host == nullptr || host->struct_size < sizeof(distimgui_host_services) || host->version < 7u)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host services version 7 is required for a trusted ImGui plugin";
        }
        return 1;
    }
    if (host->imgui_context == nullptr || host->imgui_function_table == nullptr)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host did not pass an ImGui context and function table";
        }
        return 2;
    }
    const distimgui_imgui_function_table* table = static_cast<const distimgui_imgui_function_table*>(host->imgui_function_table);
    if (table->version != DISTIMGUI_IMGUI_FUNCTION_TABLE_VERSION || table->struct_size != sizeof(distimgui_imgui_function_table))
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host ImGui function table version does not match the plugin";
        }
        return 3;
    }
    if (host->imgui_bind_context == nullptr || host->imgui_bind_context(host->user, host->imgui_context) != 0)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host rejected the ImGui context passed to the plugin";
        }
        return 4;
    }
    g_table = table;
    GImGui = static_cast<ImGuiContext*>(host->imgui_context);
    if (ImGui::GetCurrentContext() != GImGui)
    {
        g_table = nullptr;
        GImGui = nullptr;
        if (out_reason != nullptr)
        {
            *out_reason = "host ImGui context does not match the function table's current context";
        }
        return 5;
    }
    return 0;
}
''')
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("".join(lines))


def emit_forwarder_definition(decl, in_namespace=False):
    params = ", ".join(text for text, _name, _type in decl.params)
    args = call_args(decl)
    if decl.kind != cindex.CursorKind.FUNCTION_DECL:
        # Inside a member function the receiver is `this`, not the host thunk's `self`.
        names = arg_names(decl)
        args = ", ".join(["this"] + names)
    if decl.kind == cindex.CursorKind.CONSTRUCTOR:
        head = "%s::%s(%s)" % (decl.cls, decl.cls, params)
        if decl.cls == "ImGuiWindow":
            # ImGuiWindow has an ImDrawList member without a default constructor; the host
            # constructor overwrites the whole object immediately afterwards.
            head += " : DrawListInst(static_cast<ImDrawListSharedData*>(nullptr))"
        return "%s\n{\n    g_table->%s(%s);\n}\n\n" % (head, decl.slot, args)
    if decl.kind == cindex.CursorKind.DESTRUCTOR:
        return "%s::~%s()\n{\n    g_table->%s(%s);\n}\n\n" % (decl.cls, decl.cls, decl.slot, args)
    if decl.kind == cindex.CursorKind.CXX_METHOD:
        const = " const" if decl.is_const else ""
        head = "%s %s::%s(%s)%s" % (decl.ret, decl.cls, decl.name, params, const)
    else:
        prefix = "ImGui::" if decl.parent_ns == "ImGui" and not in_namespace else ""
        head = "%s %s%s(%s)" % (decl.ret, prefix, decl.name, params)
    call = "g_table->%s(%s)" % (decl.slot, args)
    if decl.ret == "void":
        body = "    %s;\n" % call
    else:
        body = "    return %s;\n" % call
    return "%s\n{\n%s}\n\n" % (head, body)


def emit_variadic_definition(decl, in_class, in_namespace=False):
    if decl.variant is None:
        raise RuntimeError("no non-variadic companion for %s" % qualified_name(decl))
    params = ", ".join(text for text, _name, _type in decl.params)
    names = arg_names(decl)
    last = names[-1] if names else None
    if last is None:
        raise RuntimeError("variadic function without fixed parameters: %s" % decl.name)
    call_args_text = ", ".join(names + ["args"])
    if decl.kind == cindex.CursorKind.CXX_METHOD:
        const = " const" if decl.is_const else ""
        head = "%s %s::%s(%s, ...)%s" % (decl.ret, decl.cls, decl.name, params, const)
        # Call the companion through the class's own forwarded definition.
        call = "%s(%s)" % (decl.variant.name, call_args_text)
    elif decl.kind == cindex.CursorKind.FUNCTION_DECL:
        if decl.parent_ns == "ImGui":
            prefix = "" if in_namespace else "ImGui::"
        else:
            prefix = ""
        head = "%s %s%s(%s, ...)" % (decl.ret, prefix, decl.name, params)
        call = "%s%s(%s)" % (prefix, decl.variant.name, call_args_text)
    else:
        raise RuntimeError("unexpected variadic declaration")
    lines = ["%s\n{\n" % head, "    va_list args;\n", "    va_start(args, %s);\n" % last]
    if decl.ret == "void":
        lines.append("    %s;\n    va_end(args);\n" % call)
    else:
        lines.append("    %s result = %s;\n    va_end(args);\n    return result;\n" % (decl.ret, call))
    lines.append("}\n\n")
    return "".join(lines)


def emit_bind_header(path):
    text = '''#pragma once

/* GENERATED by tools/gen_trusted_imgui.py - do not edit.
 *
 * Plugin-side context binding for a trusted Dear ImGui plugin. Call
 * distimgui_trusted_imgui_bind() at the start of init(), after checking the host services version
 * and ABI; it binds the plugin's private ImGui::GImGui to the one host context and installs the
 * generated function table. The host rejects a context that is not its current one. */

#include "host/distimgui_host.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /* Returns 0 on success; on failure *out_reason points to a static explanation. */
    int distimgui_trusted_imgui_bind(const distimgui_host_services* host, const char** out_reason);

#ifdef __cplusplus
}
#endif
'''
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)


def read_imgui_version(vendor):
    with open(os.path.join(vendor, "imgui.h"), "r", encoding="utf-8") as handle:
        for line in handle:
            if line.startswith("#define IMGUI_VERSION_NUM"):
                return int(line.split()[2])
    raise RuntimeError("IMGUI_VERSION_NUM not found in imgui.h")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", required=True)
    parser.add_argument("--vendor", required=True)
    parser.add_argument("--imconfig-dir", required=True)
    parser.add_argument("--clang-lib", default="")
    args = parser.parse_args()
    if args.clang_lib and os.path.isdir(args.clang_lib):
        cindex.Config.set_library_path(args.clang_lib)
    os.makedirs(args.out, exist_ok=True)
    declarations = collect_declarations(args)
    slots = assign_slots(declarations)
    variadics = [d for d in declarations if d.is_variadic]
    emit_abi_header(os.path.join(args.out, "distimgui_imgui_abi.h"), read_imgui_version(args.vendor))
    emit_abi_probe(os.path.join(args.out, "distimgui_imgui_abi_probe.cpp"))
    emit_table_header(os.path.join(args.out, "distimgui_imgui_function_table.h"), declarations)
    emit_host_table(os.path.join(args.out, "distimgui_imgui_host_table.cpp"), declarations)
    emit_plugin_forwarders(os.path.join(args.out, "distimgui_imgui_plugin_forwarders.cpp"), declarations)
    emit_bind_header(os.path.join(args.out, "distimgui_trusted_imgui.hpp"))
    print("trusted imgui: %d declarations, %d table slots, %d variadic wrappers" % (
        len(declarations), slots, len(variadics)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
