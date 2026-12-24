"""Generate the dynamic facade for distributed_imgui (variant V2).

Input:  Dear ImGui headers (imgui.h) plus the project's own dist/*.h interfaces.
Output:
  <out>/include/<...>            copies of the headers with declarations replaced by forwarders
  <out>/distimgui_api_table.h    API table: one void* slot per forwarded declaration
  <out>/distimgui_api_table.cpp  DLL-side typed wrappers + table definition
  <out>/coverage.txt             what was forwarded and what was skipped, and why

Design:
  * Declarations keep their original source text (default arguments, const-qualifiers and
    attributes survive verbatim); a body is appended that calls through the table.
  * The table stores untyped slots (`void*`), so its header needs no Dear ImGui types and can be
    included by the generated imgui.h. Each forwarder casts the slot to its exact function type,
    which keeps the call type-safe at the call site.
  * Variadic functions cannot forward varargs: they delegate to the matching <Name>V function
    declared in the same header (Dear ImGui always provides one).
  * Constructors, destructors and operators are not forwarded: a constructor cannot be called
    through a function pointer. They stay as plain declarations; see doc/03-facade.md.
"""

import argparse
import shutil
import os
import re
import sys

from clang import cindex

# These are provided by dist_imgui_abi inside every image (the application, every module, every
# plugin), not by the loaded library: forwarding them through the API table would make each image
# reach its own copy through a symbol it does not own. They stay plain declarations.
SUPPORT_FUNCTIONS = {
    "distimgui_abi_hash",
    "distimgui_abi_version",
    "distimgui_build_profile",
    "distimgui_imgui_version",
    "distimgui_host_features",
    "distimgui_compat_check",
    "distimgui_module_identity",
}

# Trailing attribute macros (IM_FMTARGS(...), IM_FMTLIST(...)) are valid on declarations but not
# on definitions in GCC, so they are dropped from the generated forwarders.
TRAILING_ATTRIBUTE = re.compile(r"\s+IM_[A-Z0-9_]+(\([^()]*\))?\s*$")

FORWARDABLE_KINDS = (cindex.CursorKind.FUNCTION_DECL, cindex.CursorKind.CXX_METHOD)
CLASS_KINDS = (cindex.CursorKind.STRUCT_DECL, cindex.CursorKind.CLASS_DECL, cindex.CursorKind.UNION_DECL)


def normalize_param_type(spelling):
    """Parameter types as written in the header are not always usable in a generated wrapper."""
    normalized = spelling.strip()
    if "[" in normalized and normalized.endswith("]"):
        head = normalized.split("[", 1)[0].strip()
        return head if head.endswith("*") else head + "*"
    return normalized


def parse_header(index, header_path, clang_args, work_dir):
    os.makedirs(work_dir, exist_ok=True)
    tmp = os.path.join(work_dir, "_facade_tu.cpp")
    with open(tmp, "w", encoding="utf-8") as handle:
        handle.write('#include "%s"\n' % header_path.replace("\\", "/"))
    try:
        return index.parse(tmp, args=clang_args, options=0)
    finally:
        try:
            os.remove(tmp)
        except OSError:
            pass


def tokens_of(cursor):
    try:
        return [token.spelling for token in cursor.get_tokens()]
    except Exception:
        return []


def is_variadic(tokens):
    return "..." in tokens


def is_const_method(tokens):
    depth = 0
    opened = False
    for position, token in enumerate(tokens):
        if token == "(":
            depth += 1
            opened = True
        elif token == ")":
            depth -= 1
            if opened and depth == 0:
                return "const" in tokens[position + 1 :]
    return False


class Entry(object):
    def __init__(self, cursor, source, origin):
        self.cursor = cursor
        self.origin = origin
        self.index = -1
        self.name = cursor.spelling
        self.is_method = cursor.kind == cindex.CursorKind.CXX_METHOD
        self.owner = cursor.semantic_parent.spelling if self.is_method else ""
        self.is_const = is_const_method(tokens_of(cursor)) if self.is_method else False
        self.args = []
        for position, argument in enumerate(cursor.get_arguments()):
            arg_type = normalize_param_type(argument.type.spelling)
            arg_name = argument.spelling or ("p%d" % position)
            self.args.append((arg_type, arg_name))
        self.ret = cursor.result_type.spelling
        self.variadic = is_variadic(tokens_of(cursor))
        self.text = source[cursor.extent.start.offset : cursor.extent.end.offset].strip()
        while TRAILING_ATTRIBUTE.search(self.text):
            self.text = TRAILING_ATTRIBUTE.sub("", self.text).strip()
        self.start = cursor.extent.start.offset
        self.end = cursor.extent.end.offset
        self.delegate = None

    @property
    def qualified(self):
        if self.is_method:
            return "%s::%s" % (self.owner, self.name)
        parent = self.cursor.semantic_parent
        if parent.kind == cindex.CursorKind.NAMESPACE and parent.spelling:
            return "%s::%s" % (parent.spelling, self.name)
        return self.name

    @property
    def self_type(self):
        return ("const %s*" % self.owner) if self.is_const else ("%s*" % self.owner)

    def function_params(self, with_self=True):
        params = []
        if with_self and self.is_method:
            params.append(self.self_type)
        params.extend(argument_type for argument_type, _ in self.args)
        return params


def collect(tu, header_path, source):
    wanted = os.path.normcase(os.path.abspath(header_path))
    entries = []
    skipped = []
    seen = set()

    for cursor in tu.cursor.walk_preorder():
        if cursor.kind not in FORWARDABLE_KINDS:
            continue
        location = cursor.location.file
        if location is None:
            continue
        if os.path.normcase(os.path.abspath(location.name)) != wanted:
            continue
        if cursor.is_definition():
            skipped.append((cursor.spelling, "has a body (no forwarding needed)"))
            continue
        if cursor.spelling in SUPPORT_FUNCTIONS:
            skipped.append((cursor.spelling, "provided by dist_imgui_abi in every image"))
            continue
        if cursor.kind == cindex.CursorKind.CXX_METHOD and cursor.semantic_parent.kind not in CLASS_KINDS:
            skipped.append((cursor.spelling, "method outside a class"))
            continue
        key = (cursor.extent.start.offset, cursor.extent.end.offset)
        if key in seen:
            continue
        seen.add(key)

        entry = Entry(cursor, source, os.path.basename(header_path))
        if not entry.text:
            skipped.append((cursor.spelling, "empty source range"))
            continue
        if entry.text.lstrip().startswith("inline"):
            skipped.append((cursor.spelling, "declared inline (defined later in the header)"))
            continue
        if any("(*" in argument_type for argument_type, _ in entry.args):
            skipped.append((cursor.spelling, "raw function-pointer parameter"))
            continue
        entries.append(entry)
    return entries, skipped


def emit_table_header(entries, out_path, abi_hash):
    lines = ["// GENERATED by tools/gen_facade.py - do not edit.", "#pragma once", ""]
    lines.append("#define DISTIMGUI_FACADE_ENTRY_COUNT %du" % len(entries))
    lines.append('#define DISTIMGUI_FACADE_ABI_HASH "%s"' % abi_hash)
    lines.append("")
    lines.append("struct DistImguiApi")
    lines.append("{")
    for entry in entries:
        lines.append("    void* fn_%d;" % entry.index)
    lines.append("};")
    lines.append("")
    lines.append('extern "C" const DistImguiApi* distimgui_api_table(void);')
    lines.append('extern "C" unsigned distimgui_api_count(void);')
    lines.append("")
    lines.append("/* Slot -> exported symbol name, for entries declared in the project's dist headers. */")
    lines.append("typedef struct DistImguiBinding")
    lines.append("{")
    lines.append("    unsigned slot;")
    lines.append("    const char* name;")
    lines.append("} DistImguiBinding;")
    lines.append('extern "C" const DistImguiBinding* distimgui_api_bindings(unsigned* count);')
    lines.append("")
    with open(out_path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))


def emit_table_source(entries, out_path, includes):
    lines = ["// GENERATED by tools/gen_facade.py - do not edit."]
    for include in includes:
        lines.append('#include "%s"' % include)
    lines.append('#include "distimgui_api_table.h"')
    lines.append("")
    lines.append('extern "C" unsigned distimgui_api_count(void) { return %du; }' % len(entries))
    lines.append("")

    for entry in entries:
        params = []
        if entry.is_method:
            params.append(entry.self_type + " self")
        params.extend("%s %s" % (argument_type, name) for argument_type, name in entry.args)
        call_args = list(name for _, name in entry.args)
        if entry.is_method:
            call = "self->%s(%s)" % (entry.name, ", ".join(call_args))
        else:
            call = "%s(%s)" % (entry.qualified, ", ".join(call_args))
        body = ("    %s;" % call) if entry.ret == "void" else ("    return %s;" % call)
        lines.append("static %s call_%d(%s)" % (entry.ret, entry.index, ", ".join(params)))
        lines.append("{")
        lines.append(body)
        lines.append("}")
        lines.append("")

    lines.append('extern "C" const DistImguiApi* distimgui_api_table(void)')
    lines.append("{")
    lines.append("    static const DistImguiApi table = {")
    for entry in entries:
        lines.append("        reinterpret_cast<void*>(&call_%d)," % entry.index)
    lines.append("    };")
    lines.append("    return &table;")
    lines.append("}")
    lines.append("")
    lines.append('extern "C" const char* const* distimgui_api_names(void)')
    lines.append("{")
    lines.append("    static const char* const names[] = {")
    for entry in entries:
        lines.append('        "%s",' % entry.qualified)
    lines.append("    };")
    lines.append("    return names;")
    lines.append("}")
    lines.append("")
    with open(out_path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))


def forwarder_body(entry, slot, call_args):
    function_type = "%s (*)(%s)" % (entry.ret, ", ".join(entry.function_params()))
    call = "reinterpret_cast<%s>(distimgui_api_table()->fn_%d)(%s)" % (function_type, slot, ", ".join(call_args))
    if entry.ret == "void":
        return "{ %s; }" % call
    return "{ return %s; }" % call


def emit_bindings(entries, out_path):
    """Slot -> exported symbol name, for entries declared in the project's own dist headers.

    Only those have C linkage and can be resolved with GetProcAddress/dlsym: the Dear ImGui
    functions are reached through the runtime, not through the table, in the variants that use
    this loader (V5).
    """
    lines = ["// GENERATED by tools/gen_facade.py - do not edit."]
    lines.append('#include "distimgui_api_table.h"')
    lines.append("")
    lines.append('extern "C" const DistImguiBinding* distimgui_api_bindings(unsigned* count)')
    lines.append("{")
    lines.append("    static const DistImguiBinding bindings[] = {")
    for entry in entries:
        if entry.origin == "imgui.h":
            continue
        lines.append('        {%du, "%s"},' % (entry.index, entry.name))
    lines.append("    };")
    lines.append("    *count = %du;" % len([e for e in entries if e.origin != "imgui.h"]))
    lines.append("    return bindings;")
    lines.append("}")
    lines.append("")
    with open(out_path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))


def emit_forward_headers(files, out_dir):
    prelude = (
        "// GENERATED by tools/gen_facade.py - do not edit.\n"
        "// Declarations in this copy are forwarders into the loaded library.\n"
        '#include "distimgui_api_table.h"\n'
        "\n"
    )
    for relative, (source, replacements) in files.items():
        target = os.path.join(out_dir, relative)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        pieces = [prelude]
        position = 0
        for start, end, text in sorted(replacements, key=lambda item: item[0]):
            pieces.append(source[position:start])
            pieces.append(text)
            position = end
        pieces.append(source[position:])
        with open(target, "w", encoding="utf-8", newline="\n") as handle:
            handle.write("".join(pieces))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--clang-lib", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--vendor", required=True)
    parser.add_argument("--dist", required=True)
    parser.add_argument("--abi-hash", default="")
    args = parser.parse_args()

    args.out = os.path.abspath(args.out)
    args.vendor = os.path.abspath(args.vendor)
    args.dist = os.path.abspath(args.dist)

    cindex.Config.set_library_path(args.clang_lib)

    imgui_header = os.path.join(args.vendor, "imgui.h")
    dist_headers = sorted(os.path.join(args.dist, name) for name in os.listdir(args.dist) if name.endswith(".h"))

    include_dir = os.path.join(args.out, "include")
    os.makedirs(include_dir, exist_ok=True)

    clang_args = ["-std=c++20", "-DIMGUI_API=", "-I", args.vendor, "-I", args.dist]
    index = cindex.Index.create()
    work_dir = os.path.join(args.out, "_tu")

    inputs = [(imgui_header, "imgui.h")]
    inputs.extend((header, os.path.join("dist", os.path.basename(header))) for header in dist_headers)

    files = {}
    entries = []
    skipped_all = []

    for header_path, relative in inputs:
        with open(header_path, "r", encoding="utf-8") as handle:
            source = handle.read()
        translation_unit = parse_header(index, header_path, clang_args, work_dir)
        found, skipped = collect(translation_unit, header_path, source)
        skipped_all.extend((os.path.basename(header_path), name, reason) for name, reason in skipped)

        by_name = {}
        for entry in found:
            by_name.setdefault((entry.owner, entry.name), []).append(entry)

        kept = []
        for entry in found:
            if entry.variadic:
                lead = [argument_type.replace(" ", "") for argument_type, _ in entry.args]
                for suffix in ("V", "v"):
                    for candidate in by_name.get((entry.owner, entry.name + suffix), []):
                        types = [argument_type.replace(" ", "") for argument_type, _ in candidate.args]
                        if len(types) == len(lead) + 1 and types[:-1] == lead and types[-1] == "va_list":
                            entry.delegate = candidate
                            break
                    if entry.delegate is not None:
                        break
                if entry.delegate is None:
                    skipped_all.append((os.path.basename(header_path), entry.name, "variadic without a usable V-variant"))
                    continue
            kept.append(entry)

        # Two passes: assign indexes, then build replacement text (delegates need their index).
        base = len(entries)
        for offset, entry in enumerate(kept):
            entry.index = base + offset

        replacements = []
        for entry in kept:
            if entry.delegate is not None:
                last_named = entry.args[-1][1] if entry.args else ""
                call_args = (["this"] if entry.is_method else []) + [name for _, name in entry.args] + ["args"]
                delegate = entry.delegate
                function_type = "%s (*)(%s)" % (delegate.ret, ", ".join(delegate.function_params()))
                call = "reinterpret_cast<%s>(distimgui_api_table()->fn_%d)(%s)" % (
                    function_type,
                    delegate.index,
                    ", ".join(call_args),
                )
                statement = call if entry.ret == "void" else "return " + call
                replacement = (
                    "inline " + entry.text + " { va_list args; va_start(args, %s); %s; va_end(args); }"
                    % (last_named, statement)
                )
            else:
                call_args = (["this"] if entry.is_method else []) + [name for _, name in entry.args]
                replacement = "inline " + entry.text + " " + forwarder_body(entry, entry.index, call_args)
            replacements.append((entry.start, entry.end, replacement))

        files[relative] = (source, replacements)
        entries.extend(kept)

    missing = {entry.delegate.index for entry in entries if entry.delegate is not None} - {entry.index for entry in entries}
    if missing:
        print("ERROR: V-variants missing from the table: %s" % sorted(missing), file=sys.stderr)
        return 1

    include_list = ["imgui.h"] + ["dist/" + os.path.basename(header) for header in dist_headers]
    emit_table_header(entries, os.path.join(args.out, "distimgui_api_table.h"), args.abi_hash)
    emit_table_source(entries, os.path.join(args.out, "distimgui_api_table.cpp"), include_list)
    emit_bindings(entries, os.path.join(args.out, "distimgui_api_bindings.cpp"))
    emit_forward_headers(files, include_dir)

    # A second copy without the transformed imgui.h, for consumers that link Dear ImGui directly
    # and only need the dist/* forwarders (V5).
    include_dist_dir = os.path.join(args.out, "include_dist")
    for relative in files:
        if relative.replace("\\", "/").startswith("dist/"):
            target = os.path.join(include_dist_dir, relative)
            os.makedirs(os.path.dirname(target), exist_ok=True)
            shutil.copyfile(os.path.join(include_dir, relative), target)

    with open(os.path.join(args.out, "coverage.txt"), "w", encoding="utf-8", newline="\n") as handle:
        handle.write("forwarded: %d\n" % len(entries))
        handle.write("skipped: %d\n" % len(skipped_all))
        for header, name, reason in skipped_all:
            handle.write("skip %s %s: %s\n" % (header, name, reason))

    print("forwarded %d declarations, skipped %d" % (len(entries), len(skipped_all)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
