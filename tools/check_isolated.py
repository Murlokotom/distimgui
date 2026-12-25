"""Checks that an isolated plugin does not depend on the host (ADR 0018).

    python tools/check_isolated.py --binary <path> --objdump <objdump> --forbid imgui dist_imgui ...

Reads the dynamic dependencies of the binary (PE: `DLL Name:` lines of `objdump -p`; ELF: `NEEDED`
entries) and fails when a dependency name contains one of the forbidden substrings. An isolated
plugin may depend on system libraries and its own runtime; it must not depend on the host
executable, on any distimgui module or on Dear ImGui.
"""

import argparse
import os
import re
import subprocess
import sys


def dependencies(objdump, binary):
    output = subprocess.run([objdump, "-p", binary], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = output.stdout.decode("utf-8", "replace")
    names = []
    for line in text.splitlines():
        match = re.search(r"DLL Name:\s*(\S+)", line)
        if match:
            names.append(match.group(1))
            continue
        match = re.search(r"NEEDED\)?\s+(\S+)$", line)
        if match:
            names.append(match.group(1))
    return names


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", required=True)
    parser.add_argument("--objdump", default="objdump")
    parser.add_argument("--forbid", nargs="*", default=["imgui", "dist_imgui"])
    args = parser.parse_args()

    if not os.path.isfile(args.binary):
        print("check_isolated: no such binary: %s" % args.binary, file=sys.stderr)
        return 2

    names = dependencies(args.objdump, args.binary)
    if not names:
        print("check_isolated: cannot read the dependencies of %s" % args.binary, file=sys.stderr)
        return 2

    forbidden = [item.lower() for item in args.forbid]
    bad = []
    for name in names:
        lower = name.lower()
        for item in forbidden:
            if item in lower:
                bad.append(name)
                break

    print("check_isolated: %s depends on %s" % (os.path.basename(args.binary), ", ".join(sorted(set(names)))))
    if bad:
        print("check_isolated: FORBIDDEN dependency: %s" % ", ".join(sorted(set(bad))), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
