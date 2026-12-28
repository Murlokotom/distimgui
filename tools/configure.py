#!/usr/bin/env python3
"""Configure distimgui into a configuration-addressed build directory.

CMake cannot redirect its own -B directory, so this wrapper computes a stable hash over the
normalized configuration options and runs `cmake -S <source> -B <source>/Build<16 hex>` with the
original arguments. Re-running with the same configuration reuses the same build directory; a
different configuration gets a different directory, so builds never overwrite each other's cache.

Usage:
    python tools/configure.py [cmake args...]

Examples:
    python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release
    python tools/configure.py -G Ninja -DSINGLE_SHARED=OFF -DSEPARATED_SHARED=ON
    python tools/configure.py -G Ninja -DBACKEND=OPENGL3_GLFW;DX11_WIN32 -DBACKEND_PLUGIN=ON

The wrapper accepts -G, -D, -U, -C, -T, -A, --toolchain, --install-prefix and --fresh; -S/-B are
rejected because the build directory is chosen by the hash. Pass `--print-dir` to print the
computed directory and exit without running CMake.
"""

from __future__ import annotations

import hashlib
import os
import subprocess
import sys

HASH_VERSION = "distimgui-build-v1"

# Options that affect the produced binaries or the test/example set. Values are normalized so
# equivalent spellings hash identically.
PACKING_OPTIONS = ("SINGLE_STATIC", "SINGLE_SHARED", "SEPARATED_SHARED")
BOOL_OPTIONS = (
    "SINGLE_STATIC",
    "SINGLE_SHARED",
    "SEPARATED_SHARED",
    "INCLUDE_IMPLOT",
    "INCLUDE_IMPLOT3D",
    "BACKEND_PLUGIN",
    "FONT_PLUGIN",
    "IPLUGIN_SUPPORT",
    "EXAMPLE",
    "DISTIMGUI_BUILD_TESTS",
    "DISTIMGUI_ENABLE_INSTALL",
    "DISTIMGUI_IMCONFIG_DRAW_IDX_32",
    "DISTIMGUI_IMCONFIG_WCHAR32",
    "DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS",
    "DISTIMGUI_IMCONFIG_USE_LEGACY_CRC32_ADLER",
    "DISTIMGUI_IMCONFIG_DISABLE_SSE",
)
PATH_OPTIONS = ("IMGUI_DIR", "IMPLOT_DIR", "IMPLOT3D_DIR", "CACHE_DIR")
STRING_OPTIONS = ("BACKEND", "DISTIMGUI_CXX_STANDARD", "DISTIMGUI_LIBCLANG")
OTHER_HASH_OPTIONS = (
    "CMAKE_BUILD_TYPE",
    "CMAKE_C_COMPILER",
    "CMAKE_CXX_COMPILER",
    "CMAKE_GENERATOR",
    "CMAKE_GENERATOR_PLATFORM",
    "CMAKE_TOOLCHAIN_FILE",
    "CMAKE_INSTALL_PREFIX",
)

TRUE_VALUES = {"1", "ON", "YES", "TRUE", "Y"}
FALSE_VALUES = {"0", "OFF", "NO", "FALSE", "N", ""}

DEFAULTS = {
    "SINGLE_STATIC": "OFF",
    "SINGLE_SHARED": "ON",
    "SEPARATED_SHARED": "OFF",
    "INCLUDE_IMPLOT": "ON",
    "INCLUDE_IMPLOT3D": "ON",
    "BACKEND": "DX11_WIN32" if os.name == "nt" else "OPENGL3_GLFW",
    "BACKEND_PLUGIN": "OFF",
    "FONT_PLUGIN": "OFF",
    "IPLUGIN_SUPPORT": "ON",
    "EXAMPLE": "ON",
    "DISTIMGUI_BUILD_TESTS": "ON",
    "DISTIMGUI_ENABLE_INSTALL": "ON",
    "DISTIMGUI_IMCONFIG_DRAW_IDX_32": "ON",
    "DISTIMGUI_IMCONFIG_WCHAR32": "OFF",
    "DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS": "OFF",
    "DISTIMGUI_IMCONFIG_USE_LEGACY_CRC32_ADLER": "OFF",
    "DISTIMGUI_IMCONFIG_DISABLE_SSE": "OFF",
    "DISTIMGUI_CXX_STANDARD": "20",
    "IMGUI_DIR": "",
    "IMPLOT_DIR": "",
    "IMPLOT3D_DIR": "",
    "CACHE_DIR": "",
    "DISTIMGUI_LIBCLANG": "C:/msys64/ucrt64/bin",
}


def normalize_bool(value: str) -> str:
    upper = value.strip().upper()
    if upper in TRUE_VALUES:
        return "ON"
    if upper in FALSE_VALUES:
        return "OFF"
    return upper


def normalize_backend(value: str) -> str:
    items = []
    for raw in value.replace(",", ";").split(";"):
        item = raw.strip()
        if not item:
            continue
        item = item.replace("+", "_").upper()
        if item not in items:
            items.append(item)
    return ";".join(items)


def normalize_path(value: str, source_dir: str) -> str:
    if not value:
        return ""
    # Paths relative to the source directory hash the same as absolute ones.
    absolute = os.path.normcase(os.path.abspath(os.path.join(source_dir, value)))
    try:
        relative = os.path.relpath(absolute, source_dir)
    except ValueError:
        relative = absolute
    if relative.startswith(".."):
        return absolute.replace("\\", "/")
    return relative.replace("\\", "/")


def parse_define(arg: str) -> tuple[str, str]:
    body = arg[2:]
    if "=" in body:
        name, value = body.split("=", 1)
    else:
        name, value = body, "ON"
    return name, value


def main(argv: list[str]) -> int:
    script_dir = os.path.dirname(os.path.abspath(__file__))
    source_dir = os.path.dirname(script_dir)

    print_dir = False
    pass_through: list[str] = []
    defines: dict[str, str] = {}
    generator = ""
    generator_platform = ""
    toolchain = ""
    install_prefix = ""
    fresh = False
    extra_env = ""

    i = 0
    while i < len(argv):
        arg = argv[i]
        if arg == "--print-dir":
            print_dir = True
            i += 1
        elif arg == "--fresh":
            fresh = True
            pass_through.append(arg)
            i += 1
        elif arg in ("-S", "-B"):
            print(f"configure.py: {arg} is chosen by the wrapper", file=sys.stderr)
            return 2
        elif arg.startswith("-S") and len(arg) > 2:
            print("configure.py: -S is chosen by the wrapper", file=sys.stderr)
            return 2
        elif arg.startswith("-B") and len(arg) > 2:
            print("configure.py: -B is chosen by the wrapper", file=sys.stderr)
            return 2
        elif arg == "-G" and i + 1 < len(argv):
            generator = argv[i + 1]
            pass_through += [arg, argv[i + 1]]
            i += 2
        elif arg == "-A" and i + 1 < len(argv):
            generator_platform = argv[i + 1]
            pass_through += [arg, argv[i + 1]]
            i += 2
        elif arg == "-T" and i + 1 < len(argv):
            toolchain = argv[i + 1]
            pass_through += [arg, argv[i + 1]]
            i += 2
        elif arg == "-D" and i + 1 < len(argv):
            name, value = parse_define("-D" + argv[i + 1])
            defines[name] = value
            pass_through += [arg, argv[i + 1]]
            i += 2
        elif arg.startswith("-D") and len(arg) > 2:
            name, value = parse_define(arg)
            defines[name] = value
            pass_through.append(arg)
            i += 1
        elif arg.startswith("--toolchain") or arg.startswith("-DCMAKE_TOOLCHAIN_FILE"):
            pass_through.append(arg)
            if arg == "--toolchain" and i + 1 < len(argv):
                toolchain = argv[i + 1]
                pass_through.append(argv[i + 1])
                i += 2
            else:
                i += 1
        elif arg == "--install-prefix" and i + 1 < len(argv):
            install_prefix = argv[i + 1]
            pass_through += [arg, argv[i + 1]]
            i += 2
        elif arg == "--warn-uninitialized":
            pass_through.append(arg)
            i += 1
        elif arg.startswith("-U") or arg in ("-C", "-Wdev"):
            pass_through.append(arg)
            i += 1
            if arg in ("-C",) and i < len(argv):
                pass_through.append(argv[i])
                i += 1
        else:
            print(f"configure.py: unsupported argument '{arg}'", file=sys.stderr)
            return 2

    lines = [HASH_VERSION]
    for name in sorted(BOOL_OPTIONS):
        value = defines.get(name, DEFAULTS[name])
        lines.append(f"{name}={normalize_bool(value)}")
    for name in sorted(PATH_OPTIONS):
        value = defines.get(name, DEFAULTS[name])
        lines.append(f"{name}={normalize_path(value, source_dir)}")
    for name in sorted(STRING_OPTIONS):
        value = defines.get(name, DEFAULTS[name])
        if name == "BACKEND":
            value = normalize_backend(value)
        elif name == "DISTIMGUI_CXX_STANDARD":
            value = value.strip()
        elif name == "DISTIMGUI_LIBCLANG":
            value = normalize_path(value, source_dir) if value else ""
        lines.append(f"{name}={value}")
    for name in sorted(OTHER_HASH_OPTIONS):
        if name in defines:
            value = defines[name]
        elif name == "CMAKE_GENERATOR":
            value = generator or os.environ.get("CMAKE_GENERATOR", "")
        elif name == "CMAKE_GENERATOR_PLATFORM":
            value = generator_platform
        elif name == "CMAKE_TOOLCHAIN_FILE":
            value = toolchain
        elif name == "CMAKE_INSTALL_PREFIX":
            value = install_prefix
        else:
            value = ""
        if name == "CMAKE_TOOLCHAIN_FILE" and value:
            value = os.path.normcase(os.path.abspath(value)).replace(chr(92), "/")
        if name == "CMAKE_INSTALL_PREFIX" and value:
            value = os.path.normcase(os.path.abspath(value)).replace(chr(92), "/")
        lines.append(f"{name}={value}")
    # Compiler environment variables participate when no explicit compiler was given.
    for env_name in ("CC", "CXX", "CMAKE_GENERATOR", "CMAKE_BUILD_TYPE"):
        value = os.environ.get(env_name, "")
        if value:
            extra_env += f"{env_name}={value}\n"
    payload = "\n".join(lines) + "\n" + extra_env
    digest = hashlib.sha256(payload.encode("utf-8")).hexdigest()[:16]
    build_dir = os.path.join(source_dir, f"Build{digest}")

    if print_dir:
        print(build_dir)
        return 0

    command = ["cmake", "-S", source_dir, "-B", build_dir] + pass_through
    print(f"configure.py: {build_dir}", flush=True)
    print("configure.py: " + " ".join(command), flush=True)
    return subprocess.call(command)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
