"""Checks that documentation links stay inside the repository and resolve (agents/docs.md).

Everything under the project directory is publishable; anything outside it is not, so a relative link
that climbs above the repository root is an error even when the file exists on the author's machine.

    python tools/check_links.py            # every tracked *.md
    python tools/check_links.py --path DIR # an arbitrary directory (self-test)

Checks: relative file links exist, relative links never leave the repository, and `file.md#anchor`
anchors match a heading. External http(s) links are listed but not fetched: the check runs offline.
"""

import argparse
import os
import re
import subprocess
import sys
import urllib.parse

FENCE = re.compile(r"^\s*(```|~~~)")
INLINE_CODE = re.compile(r"`[^`]*`")
INLINE_LINK = re.compile(r"!?\[[^\]]*\]\(\s*(<[^>]*>|[^)\s]+)(?:\s+\"[^\"]*\")?\s*\)")
REFERENCE_DEFINITION = re.compile(r"^\s*\[[^\]]+\]:\s*(\S+)")
HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*#*\s*$")
HTML_ANCHOR = re.compile(r"<a\s+(?:name|id)=\"([^\"]+)\"")


def slug(text):
    """GitHub's heading anchor: lower case, punctuation dropped, spaces to hyphens."""
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text)  # links keep their text
    text = re.sub(r"[`*_~]", "", text)
    text = text.strip().lower()
    text = re.sub(r"[^\w\s-]", "", text, flags=re.UNICODE)
    text = re.sub(r"\s+", "-", text)
    return text


def anchors_of(path):
    found = set()
    seen = {}
    in_fence = False
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        for line in handle:
            if FENCE.match(line):
                in_fence = not in_fence
                continue
            if in_fence:
                continue
            match = HEADING.match(line)
            if match:
                base = slug(match.group(2))
                count = seen.get(base, 0)
                seen[base] = count + 1
                found.add(base if count == 0 else "%s-%d" % (base, count))
            for anchor in HTML_ANCHOR.findall(line):
                found.add(anchor)
    return found


def links_of(path):
    """Yields (line number, target) for every link outside fenced and inline code."""
    in_fence = False
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        for number, line in enumerate(handle, 1):
            if FENCE.match(line):
                in_fence = not in_fence
                continue
            if in_fence:
                continue
            cleaned = INLINE_CODE.sub("", line)
            for match in INLINE_LINK.finditer(cleaned):
                target = match.group(1)
                if target.startswith("<") and target.endswith(">"):
                    target = target[1:-1]
                yield number, target
            match = REFERENCE_DEFINITION.match(cleaned)
            if match:
                yield number, match.group(1).strip("<>")


def markdown_files(root):
    try:
        output = subprocess.check_output(["git", "-C", root, "ls-files", "-z", "*.md"])
        names = [name for name in output.decode("utf-8", "replace").split("\0") if name]
    except (OSError, subprocess.CalledProcessError):
        names = []
        for base, _, files in os.walk(root):
            for name in files:
                if name.endswith(".md"):
                    names.append(os.path.relpath(os.path.join(base, name), root))
    return names


def check(root, files):
    root = os.path.abspath(root)
    errors = []
    external = set()
    for relative in files:
        path = os.path.join(root, relative)
        if not os.path.isfile(path):
            continue
        directory = os.path.dirname(path)
        for number, target in links_of(path):
            if not target or target.startswith("#"):
                continue
            if re.match(r"^[a-z][a-z0-9+.-]*:", target, re.IGNORECASE):
                if target.startswith(("http://", "https://")):
                    external.add(target.split("#")[0])
                continue
            raw_path, _, anchor = target.partition("#")
            raw_path = urllib.parse.unquote(raw_path)
            resolved = os.path.normpath(os.path.join(directory, raw_path))
            if resolved != root and not resolved.startswith(root + os.sep):
                errors.append((relative, number, "escapes the repository: %s" % target))
                continue
            if not os.path.exists(resolved):
                errors.append((relative, number, "missing: %s" % target))
                continue
            if anchor and resolved.lower().endswith(".md"):
                if anchor not in anchors_of(resolved):
                    errors.append((relative, number, "missing anchor: %s" % target))
    return errors, external


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    parser.add_argument("--path", default=None, help="scan this directory instead of tracked files")
    args = parser.parse_args()

    if args.path:
        root = os.path.abspath(args.path)
        files = []
        for base, _, names in os.walk(root):
            for name in names:
                if name.endswith(".md"):
                    files.append(os.path.relpath(os.path.join(base, name), root))
    else:
        root = os.path.abspath(args.root)
        files = markdown_files(root)

    errors, external = check(root, files)

    print("check_links: %d file(s), %d external link(s)" % (len(files), len(external)))
    if not errors:
        return 0

    for path, number, message in errors:
        print("%s:%d: %s" % (path, number, message), file=sys.stderr)
    print("check_links: %d broken link(s)" % len(errors), file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
