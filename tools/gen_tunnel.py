"""Generate the widget tunnel adapters (ADR 0012).

Input:  third_party/imgui/imgui.h
Output: <out>/distimgui_tunnel_imgui.cpp   - one adapter + signature per tunnelable function
        <out>/tunnel_coverage.txt          - what was tunnelled and what was skipped, and why

A function is tunnelable when every parameter and the return value map onto the ABI kinds declared
in include/tunnel/distimgui_tunnel.h. The mapping keeps the call an in/out operation: a parameter
that Dear ImGui fills (`float* v`, `bool* p_open`, `float col[4]`, `float& out_r`) stays a pointer to
caller storage.

Parameter modes:

  value    by value or by const reference; the adapter passes a copy.
  ptr_out  non-const pointer; the caller's storage is read, the call writes it back.
  ref_out  non-const reference; same, but the call binds to the local copy.
  ptr_in   pointer to a const record (`const ImVec2* = NULL`); nullptr when the caller omits it.

Rules worth knowing when reading the output:

  * a parameter with a C++ default makes the rest of the slots optional; the generator copies the
    default expression from the header verbatim, so the adapter always calls with a full argument
    list (the "prefix plus defaults" rule);
  * `const float* values, int values_count` is one slot: the length is the slot's count;
  * an array parameter (`float col[4]`) is one fixed-length FLOATS slot;
  * overloads are allowed: the registry tries the candidates in order, and each adapter validates
    the whole argument list before it calls Dear ImGui;
  * variadic functions, function pointers, string arrays and records other than ImVec2/ImVec4 are
    skipped; every skip is listed in tunnel_coverage.txt.
"""

import argparse
import os
import sys

from clang import cindex

INTEGER_KINDS = {
    cindex.TypeKind.INT,
    cindex.TypeKind.UINT,
    cindex.TypeKind.SHORT,
    cindex.TypeKind.USHORT,
    cindex.TypeKind.LONG,
    cindex.TypeKind.ULONG,
    cindex.TypeKind.LONGLONG,
    cindex.TypeKind.ULONGLONG,
    cindex.TypeKind.CHAR_S,
    cindex.TypeKind.UCHAR,
    cindex.TypeKind.SCHAR,
}

SCALAR_KIND = {
    cindex.TypeKind.FLOAT: "FLOAT",
    cindex.TypeKind.DOUBLE: "DOUBLE",
    cindex.TypeKind.BOOL: "BOOL",
}

ZERO = {"INT": "0", "FLOAT": "0.0f", "DOUBLE": "0.0", "BOOL": "false"}
STORAGE = {"INT": "int", "FLOAT": "float", "DOUBLE": "double", "BOOL": "bool"}

NULL_DEFAULTS = (None, "NULL", "nullptr", "0")

# imgui.h declares these with IMGUI_API, but they are defined in imgui_demo.cpp, which the tunnel
# does not link. Listing them here keeps the tunnel table free of unsatisfied symbols.
DEMO_ONLY = {"ShowDemoWindow", "ShowAboutWindow", "ShowStyleSelector", "ShowUserGuide"}

# imgui.h declares these unconditionally, but imgui.cpp only implements them while debug tools are
# enabled (IMGUI_DISABLE_DEBUG_TOOLS off). Skip them in that variant so the table still links.
DEBUG_TOOLS_ONLY = {"DebugTextEncoding", "DebugFlashStyleColor"}


class Unsupported(Exception):
    pass


def strip_type(spelling):
    """Type spelling usable in a cast: no const, no reference."""
    text = spelling.replace("const", " ").replace("&", " ")
    return " ".join(text.split())


def split_parameters(text):
    """Split a declaration's parameter list; return each parameter's default expression or None."""
    open_paren = text.find("(")
    if open_paren < 0:
        return []
    chunks = []
    depth = 0
    quote = None
    start = open_paren + 1
    index = start
    while index < len(text):
        character = text[index]
        if quote is not None:
            if character == "\\":
                index += 2
                continue
            if character == quote:
                quote = None
        elif character in "\"'":
            quote = character
        elif character == "(":
            depth += 1
        elif character == ")":
            if depth == 0:
                chunk = text[start:index]
                if chunk.strip() and chunk.strip() != "void":
                    chunks.append(chunk)
                break
            depth -= 1
        elif character == "," and depth == 0:
            chunks.append(text[start:index])
            start = index + 1
        index += 1

    defaults = []
    for chunk in chunks:
        depth = 0
        quote = None
        split_at = -1
        position = 0
        while position < len(chunk):
            character = chunk[position]
            if quote is not None:
                if character == "\\":
                    position += 2
                    continue
                if character == quote:
                    quote = None
            elif character in "\"'":
                quote = character
            elif character in "([{":
                depth += 1
            elif character in ")]}":
                depth -= 1
            elif character == "=" and depth == 0 and chunk[position + 1:position + 2] != "=":
                split_at = position
                break
            position += 1
        defaults.append(None if split_at < 0 else chunk[split_at + 1:].strip())
    return defaults


def scalar_slot(kind, mode):
    return {"kind": kind, "consumed": 1, "mode": mode, "type": "int" if kind == "INT" else STORAGE[kind]}


def classify(argument, following):
    """Return a slot description for one parameter, or raise Unsupported."""
    type_ = argument.type
    if type_.kind == cindex.TypeKind.LVALUEREFERENCE:
        inner = type_.get_pointee()
        reference = True
    elif type_.kind == cindex.TypeKind.RVALUEREFERENCE:
        raise Unsupported("rvalue reference")
    else:
        inner = type_
        reference = False
    canonical = inner.get_canonical()

    if canonical.kind == cindex.TypeKind.CONSTANTARRAY:
        element = canonical.element_type.get_canonical()
        if element.kind != cindex.TypeKind.FLOAT:
            raise Unsupported("array of a non-float type")
        count = canonical.get_array_size()
        if count < 2 or count > 4:
            raise Unsupported("float array of %d elements" % count)
        return {"kind": "FLOATS", "consumed": 1, "mode": "value", "fixed": count, "type": "float"}

    if canonical.kind == cindex.TypeKind.POINTER:
        pointee = canonical.get_pointee()
        pointee_canonical = pointee.get_canonical()
        if pointee_canonical.kind in (cindex.TypeKind.FUNCTIONPROTO, cindex.TypeKind.POINTER):
            raise Unsupported("function pointer or pointer to pointer")

        if pointee_canonical.kind == cindex.TypeKind.VOID:
            return {"kind": "PTR", "consumed": 1, "mode": "value", "type": "void*", "cast": None}

        if pointee_canonical.kind == cindex.TypeKind.CHAR_S:
            if pointee.is_const_qualified():
                return {"kind": "STR", "consumed": 1, "mode": "value", "type": "const char*"}
            if following is not None and "size_t" in following.type.spelling:
                return {"kind": "BUF", "consumed": 2, "mode": "value",
                        "type": strip_type(following.type.spelling)}
            raise Unsupported("char pointer that is neither a string nor a buffer")

        if pointee_canonical.kind in INTEGER_KINDS or pointee_canonical.kind in SCALAR_KIND:
            kind = SCALAR_KIND.get(pointee_canonical.kind, "INT")
            if not pointee.is_const_qualified():
                slot = scalar_slot(kind, "ptr_out")
                slot["type"] = strip_type(pointee.spelling)
                return slot
            if following is not None and following.type.get_canonical().kind in INTEGER_KINDS:
                array = {"FLOAT": "FLOATS", "DOUBLE": "DOUBLES"}.get(kind, "INTS")
                return {"kind": array, "consumed": 2, "mode": "value",
                        "type": strip_type(pointee.spelling)}
            raise Unsupported("const pointer to a scalar without a length")

        if pointee_canonical.kind == cindex.TypeKind.RECORD:
            name = strip_type(pointee_canonical.spelling)
            if name in ("ImVec2", "ImVec4"):
                return {"kind": "VEC2" if name == "ImVec2" else "VEC4", "consumed": 1,
                        "mode": "ptr_in" if pointee.is_const_qualified() else "ptr_out", "type": name}
            raise Unsupported("pointer to record %s" % name)

        raise Unsupported("pointer to %s" % pointee_canonical.spelling)

    if canonical.kind == cindex.TypeKind.RECORD:
        name = strip_type(canonical.spelling)
        if name in ("ImVec2", "ImVec4"):
            return {"kind": "VEC2" if name == "ImVec2" else "VEC4", "consumed": 1,
                    "mode": "value", "type": name}
        raise Unsupported("record %s" % name)

    if canonical.kind == cindex.TypeKind.ENUM:
        # Real enums (ImGuiDir, ImGuiKey) travel as an int and are cast back at the call.
        slot = scalar_slot("INT", "ref_out" if reference and not inner.is_const_qualified() else "value")
        slot["type"] = strip_type(inner.spelling)
        return slot

    if canonical.kind == cindex.TypeKind.BOOL:
        mode = "ref_out" if reference and not inner.is_const_qualified() else "value"
        return scalar_slot("BOOL", mode)

    if canonical.kind == cindex.TypeKind.FLOAT:
        mode = "ref_out" if reference and not inner.is_const_qualified() else "value"
        slot = scalar_slot("FLOAT", mode)
        slot["type"] = strip_type(inner.spelling)
        return slot

    if canonical.kind == cindex.TypeKind.DOUBLE:
        mode = "ref_out" if reference and not inner.is_const_qualified() else "value"
        slot = scalar_slot("DOUBLE", mode)
        slot["type"] = strip_type(inner.spelling)
        return slot

    if canonical.kind in INTEGER_KINDS:
        if canonical.get_size() > 4:
            # 64-bit integers (ImTextureID) travel as an opaque pointer-sized value.
            return {"kind": "PTR", "consumed": 1, "mode": "value",
                    "type": strip_type(inner.spelling), "cast": "reinterpret"}
        slot = scalar_slot("INT", "ref_out" if reference and not inner.is_const_qualified() else "value")
        slot["type"] = strip_type(inner.spelling)
        return slot

    raise Unsupported("type %s" % inner.spelling)


def build_entry(cursor, header_text):
    if cursor.get_num_template_arguments() != -1:
        raise Unsupported("template")

    return_type = cursor.result_type
    canonical_return = return_type.get_canonical()
    if canonical_return.kind == cindex.TypeKind.VOID:
        returns = 0
    elif canonical_return.kind == cindex.TypeKind.BOOL:
        returns = 1
    elif canonical_return.kind in INTEGER_KINDS and canonical_return.get_size() <= 4:
        returns = 1
    else:
        raise Unsupported("return type %s" % return_type.spelling)

    arguments = list(cursor.get_arguments())
    text = header_text[cursor.extent.start.offset:cursor.extent.end.offset]

    if cursor.spelling in DEMO_ONLY:
        raise Unsupported("defined in imgui_demo, which the tunnel does not link")
    defaults = split_parameters(text)
    if len(defaults) != len(arguments):
        raise Unsupported("cannot split the parameter list")

    slots = []
    position = 0
    while position < len(arguments):
        argument = arguments[position]
        following = arguments[position + 1] if position + 1 < len(arguments) else None
        slot = classify(argument, following)
        slot["default"] = defaults[position]
        if slot["consumed"] == 2:
            if defaults[position + 1] is not None:
                raise Unsupported("array length parameter has a default")
            slot["count_type"] = strip_type(following.type.spelling)
        slots.append(slot)
        position += slot["consumed"]

    first_default = len(slots)
    for index, slot in enumerate(slots):
        if slot["default"] is not None:
            first_default = index
            break
    for slot in slots[first_default:]:
        if slot["default"] is None:
            raise Unsupported("a parameter without a default follows a defaulted one")
        if slot["mode"] in ("ptr_in", "ptr_out") and slot["default"] not in NULL_DEFAULTS:
            raise Unsupported("pointer parameter with a non-null default")
        if slot["kind"] in ("BUF", "FLOATS", "DOUBLES", "INTS"):
            raise Unsupported("array parameter with a default")
    for slot in slots:
        if slot["mode"] == "ref_out" and slot["default"] is not None:
            raise Unsupported("reference parameter with a default")

    return {
        "name": cursor.spelling,
        "slots": slots,
        "min_args": first_default,
        "max_args": len(slots),
        "returns": returns,
        "result_type": strip_type(return_type.spelling),
    }


def scalar_call(slot, index):
    type_ = slot["type"]
    if slot["kind"] == "INT":
        return "s%d" % index if type_ == "int" else "static_cast<%s>(s%d)" % (type_, index)
    if slot["kind"] == "FLOAT":
        return "s%d" % index if type_ == "float" else "static_cast<%s>(s%d)" % (type_, index)
    if slot["kind"] == "DOUBLE":
        return "s%d" % index if type_ == "double" else "static_cast<%s>(s%d)" % (type_, index)
    return "s%d" % index


def emit_slot(slot, index, required, lines):
    kind = slot["kind"]
    mode = slot["mode"]
    default = slot["default"]

    if kind in ("INT", "FLOAT", "DOUBLE", "BOOL"):
        storage = STORAGE[kind]
        read = "*static_cast<int*>(args[%d].value) != 0" % index if kind == "BOOL" else \
            "*static_cast<%s*>(args[%d].value)" % (storage, index)
        if mode == "value":
            if required:
                lines.append("    const %s s%d = %s;\n" % (storage, index, read))
            else:
                lines.append("    %s s%d = %s;\n" % (storage, index, default if default is not None else ZERO[kind]))
                lines.append("    if (count > %du) { s%d = %s; }\n" % (index, index, read))
            slot["call"] = scalar_call(slot, index)
            slot["writeback"] = None
            return

        if required:
            lines.append("    %s s%d = %s;\n" % (storage, index, read))
        else:
            lines.append("    %s s%d = %s;\n" % (storage, index, ZERO[kind]))
            lines.append("    if (count > %du) { s%d = %s; }\n" % (index, index, read))
        if mode == "ptr_out":
            slot["call"] = "&s%d" % index if required else "(count > %du ? &s%d : nullptr)" % (index, index)
        else:
            slot["call"] = "s%d" % index
        if kind == "BOOL":
            write = "*static_cast<int*>(args[%d].value) = s%d ? 1 : 0;\n" % (index, index)
        else:
            write = "*static_cast<%s*>(args[%d].value) = s%d;\n" % (storage, index, index)
        slot["writeback"] = ("    " + write) if required else \
            ("    if (count > %du) { %s}\n" % (index, write))
        return

    if kind == "STR":
        if required:
            lines.append("    const char* s%d = static_cast<const char*>(args[%d].value);\n" % (index, index))
        else:
            lines.append("    const char* s%d = %s;\n" % (index, default if default is not None else "nullptr"))
            lines.append("    if (count > %du) { s%d = static_cast<const char*>(args[%d].value); }\n"
                         % (index, index, index))
        slot["call"] = "s%d" % index
        slot["writeback"] = None
        return

    if kind == "BUF":
        lines.append("    char* s%d = static_cast<char*>(args[%d].value);\n" % (index, index))
        lines.append("    const %s s_n%d = static_cast<%s>(args[%d].capacity);\n"
                     % (slot["type"], index, slot["type"], index))
        slot["call"] = "s%d, s_n%d" % (index, index)
        slot["writeback"] = None
        return

    if kind in ("VEC2", "VEC4"):
        count = 2 if kind == "VEC2" else 4
        zero = "ImVec%d(%s)" % (count, ", ".join(["0"] * count))
        reads = " ".join("s%d.%s = v%d[%d];" % (index, "xyzw"[component], index, component)
                         for component in range(count))
        writes = " ".join("v%d[%d] = s%d.%s;" % (index, component, index, "xyzw"[component])
                          for component in range(count))
        pointer = "const float*" if mode in ("value", "ptr_in") else "float*"

        lines.append("    ImVec%d s%d = %s;\n" % (
            count, index, default if (default is not None and mode == "value") else zero))
        if required or mode in ("ptr_out", "ref_out"):
            lines.append("    %s v%d = static_cast<%s>(args[%d].value);\n" % (pointer, index, pointer, index))
            lines.append("    { %s }\n" % reads)
        else:
            lines.append("    if (count > %du)\n    {\n" % index)
            lines.append("        %s v%d = static_cast<%s>(args[%d].value);\n" % (pointer, index, pointer, index))
            lines.append("        %s\n    }\n" % reads)

        if mode == "ptr_in":
            slot["call"] = "&s%d" % index if required else "(count > %du ? &s%d : nullptr)" % (index, index)
        elif mode == "ptr_out":
            slot["call"] = "&s%d" % index if required else "(count > %du ? &s%d : nullptr)" % (index, index)
        else:
            slot["call"] = "s%d" % index

        if mode in ("ptr_out", "ref_out"):
            write = "{ float* target = static_cast<float*>(args[%d].value); %s }\n" % (index, writes)
            slot["writeback"] = ("    " + write) if required else \
                ("    if (count > %du) %s" % (index, write))
        else:
            slot["writeback"] = None
        return

    if kind == "FLOATS" and slot.get("fixed"):
        count = slot["fixed"]
        lines.append("    if (args[%d].count < %du) { return DISTIMGUI_CALL_KIND_MISMATCH; }\n" % (index, count))
        lines.append("    float s%d[%d] = {%s};\n" % (index, count, ", ".join(["0.0f"] * count)))
        lines.append("    { const float* source = static_cast<const float*>(args[%d].value);\n" % index)
        lines.append("      for (uint32_t i = 0; i < %du; i++) { s%d[i] = source[i]; } }\n" % (count, index))
        slot["call"] = "s%d" % index
        slot["writeback"] = ("    if (args[%d].count >= %du)\n    {\n"
                             "        float* target = static_cast<float*>(args[%d].value);\n"
                             "        for (uint32_t i = 0; i < %du; i++) { target[i] = s%d[i]; }\n    }\n") % (
            index, count, index, count, index)
        return

    if kind in ("FLOATS", "DOUBLES", "INTS"):
        element = {"FLOATS": "float", "DOUBLES": "double", "INTS": "int"}[kind]
        lines.append("    const %s* s%d = static_cast<const %s*>(args[%d].value);\n" % (element, index, element, index))
        lines.append("    const int s_c%d = static_cast<int>(args[%d].count);\n" % (index, index))
        slot["call"] = "s%d, s_c%d" % (index, index)
        slot["writeback"] = None
        return

    if kind == "PTR":
        lines.append("    void* s%d = args[%d].value;\n" % (index, index))
        if slot.get("cast") == "reinterpret":
            slot["call"] = "reinterpret_cast<%s>(s%d)" % (slot["type"], index)
        elif slot["type"] == "void*":
            slot["call"] = "s%d" % index
        else:
            slot["call"] = "static_cast<%s>(s%d)" % (slot["type"], index)
        slot["writeback"] = None
        return

    raise Unsupported("emitter missing kind %s" % kind)


def emit_entry(entry, index):
    lines = ["static int adapt_%d(distimgui_arg* args, uint32_t count, int* result)\n{\n" % index]
    lines.append("    (void)args;\n    (void)count;\n    (void)result;\n")
    if entry["min_args"]:
        lines.append("    if (count < %du) { return DISTIMGUI_CALL_TOO_FEW_ARGS; }\n" % entry["min_args"])
    if entry["max_args"]:
        lines.append("    if (count > %du) { return DISTIMGUI_CALL_TOO_MANY_ARGS; }\n" % entry["max_args"])

    for slot_index, slot in enumerate(entry["slots"]):
        guard = "args[%d].kind != DISTIMGUI_ARG_%s || args[%d].value == nullptr" % (
            slot_index, slot["kind"], slot_index)
        if slot_index < entry["min_args"]:
            lines.append("    if (%s) { return DISTIMGUI_CALL_KIND_MISMATCH; }\n" % guard)
        else:
            lines.append("    if (count > %du && (%s)) { return DISTIMGUI_CALL_KIND_MISMATCH; }\n"
                         % (slot_index, guard))

    for slot_index, slot in enumerate(entry["slots"]):
        emit_slot(slot, slot_index, slot_index < entry["min_args"], lines)

    call = "ImGui::%s(%s)" % (entry["name"], ", ".join(slot["call"] for slot in entry["slots"]))
    if entry["returns"] == 0:
        lines.append("    %s;\n" % call)
        lines.append("    if (result != nullptr) { *result = 0; }\n")
    elif entry["result_type"] == "bool":
        lines.append("    const bool r = %s;\n" % call)
        lines.append("    if (result != nullptr) { *result = r ? 1 : 0; }\n")
    else:
        lines.append("    const %s r = %s;\n" % (entry["result_type"], call))
        lines.append("    if (result != nullptr) { *result = static_cast<int>(r); }\n")

    for slot in entry["slots"]:
        if slot.get("writeback"):
            lines.append(slot["writeback"])

    lines.append("    return DISTIMGUI_CALL_OK;\n}\n")
    return "".join(lines)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--clang-lib", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--vendor", required=True)
    parser.add_argument("--imconfig-dir", default="", help="directory containing distimgui_imconfig.h")
    args = parser.parse_args()

    args.out = os.path.abspath(args.out)
    args.vendor = os.path.abspath(args.vendor)
    os.makedirs(args.out, exist_ok=True)
    cindex.Config.set_library_path(args.clang_lib)

    header = os.path.join(args.vendor, "imgui.h")
    with open(header, "r", encoding="utf-8") as handle:
        header_text = handle.read()

    parse_args = ["-std=c++20", "-DIMGUI_API=", "-I", args.vendor]
    debug_tools_disabled = False
    if args.imconfig_dir:
        imconfig_path = os.path.join(args.imconfig_dir, "distimgui_imconfig.h")
        with open(imconfig_path, "r", encoding="utf-8") as handle:
            for line in handle:
                stripped = line.strip()
                if stripped == "#define IMGUI_DISABLE_DEBUG_TOOLS":
                    debug_tools_disabled = True
        parse_args += ['-DIMGUI_USER_CONFIG="distimgui_imconfig.h"', "-I", args.imconfig_dir]
    translation_unit = os.path.join(args.out, "_tunnel_tu.cpp")
    with open(translation_unit, "w", encoding="utf-8") as handle:
        handle.write('#include "imgui.h"\n')
    tu = cindex.Index.create().parse(translation_unit, args=parse_args)
    os.remove(translation_unit)

    candidates = []
    for cursor in tu.cursor.walk_preorder():
        if cursor.kind != cindex.CursorKind.FUNCTION_DECL:
            continue
        if not cursor.spelling or cursor.location.file is None:
            continue
        if os.path.normcase(os.path.abspath(cursor.location.file.name)) != os.path.normcase(os.path.abspath(header)):
            continue
        parent = cursor.semantic_parent
        if parent.kind == cindex.CursorKind.NAMESPACE and parent.spelling == "ImGui":
            candidates.append(cursor)

    entries = []
    skipped = []
    for cursor in candidates:
        if "..." in [token.spelling for token in cursor.get_tokens()]:
            skipped.append((cursor.spelling, "variadic"))
            continue
        if debug_tools_disabled and cursor.spelling in DEBUG_TOOLS_ONLY:
            skipped.append((cursor.spelling, "IMGUI_DISABLE_DEBUG_TOOLS"))
            continue
        try:
            entries.append(build_entry(cursor, header_text))
        except Unsupported as reason:
            skipped.append((cursor.spelling, str(reason)))

    entries.sort(key=lambda item: (item["name"], item["max_args"]))

    lines = ["// GENERATED by tools/gen_tunnel.py - do not edit.\n",
             '#include "imgui.h"\n',
             '#include "tunnel/distimgui_tunnel.h"\n',
             "\nnamespace\n{\n"]

    for index, entry in enumerate(entries):
        lines.append(emit_entry(entry, index))
        lines.append("\n")

    for index, entry in enumerate(entries):
        kinds = ", ".join("DISTIMGUI_ARG_" + slot["kind"] for slot in entry["slots"])
        lines.append("const uint32_t kinds_%d[] = {%s};\n" % (index, kinds if kinds else "DISTIMGUI_ARG_INT"))

    lines.append("\nconst distimgui_tunnel_entry entries[] = {\n")
    for index, entry in enumerate(entries):
        lines.append('    {"%s", %du, %du, %du, kinds_%d, &adapt_%d},\n' % (
            entry["name"], entry["min_args"], entry["max_args"], entry["returns"], index, index))
    lines.append("};\n}\n\n")
    lines.append('extern "C" void distimgui_tunnel_register_imgui(void)\n{\n')
    lines.append('    distimgui_tunnel_register_module("imgui", entries, '
                 'static_cast<uint32_t>(sizeof(entries) / sizeof(entries[0])));\n')
    lines.append("    distimgui_tunnel_install();\n}\n")

    with open(os.path.join(args.out, "distimgui_tunnel_imgui.cpp"), "w", encoding="utf-8", newline="\n") as handle:
        handle.write("".join(lines))

    with open(os.path.join(args.out, "tunnel_coverage.txt"), "w", encoding="utf-8", newline="\n") as handle:
        handle.write("tunnelled: %d\n" % len(entries))
        handle.write("skipped: %d\n" % len(skipped))
        for name, reason in sorted(skipped):
            handle.write("skip %s: %s\n" % (name, reason))

    print("tunnel: %d functions, %d skipped" % (len(entries), len(skipped)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
