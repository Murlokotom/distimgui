"""Blocks a push that would publish credentials (agents/secrets.md).

Scans the tracked files of the repository, and optionally its history, for tokens, passwords, private
keys and URLs with credentials. Deliberately simple: pattern matching catches the mistakes that
actually happen (a token pasted into a document, a password in an example config), not every possible
secret.

    python tools/scan_secrets.py            # tracked files
    python tools/scan_secrets.py --history  # also every blob in git log -p
    python tools/scan_secrets.py --path DIR # arbitrary directory (self-test)

Exit code 1 on a finding. Placeholders are allowed: a line may carry `scan_secrets:allow` to be
skipped, which is how documentation shows the shape of a token without publishing one.
"""

import argparse
import os
import re
import subprocess
import sys

# (name, pattern). Case-insensitive where the placeholder text varies in practice.
RULES = [
    ("github-token", re.compile(r"\b(?:ghp|gho|ghu|ghs|ghr)_[A-Za-z0-9]{20,}\b")),
    ("github-fine-grained", re.compile(r"\bgithub_pat_[A-Za-z0-9_]{20,}\b")),
    ("aws-key", re.compile(r"\b(?:AKIA|ASIA)[0-9A-Z]{16}\b")),
    ("private-key", re.compile(r"-----BEGIN [A-Z ]*PRIVATE KEY-----")),
    ("slack-token", re.compile(r"\bxox[baprs]-[A-Za-z0-9-]{10,}\b")),
    ("openai-key", re.compile(r"\bsk-[A-Za-z0-9]{32,}\b")),
    ("url-credentials", re.compile(r"\b[a-z][a-z0-9+.-]*://[^/\s:@]+:[^/\s@]+@\S+", re.IGNORECASE)),
    (
        "generic-secret",
        re.compile(
            r"(?i)\b(?:password|passwd|pwd|secret|api[_-]?key|access[_-]?token|client[_-]?secret)\b"
            r"\s*[:=]\s*['\"]?([^\s'\"]{6,})"
        ),
    ),
]

# Values that are obviously not a credential. Compared lower-case, after trimming quotes.
PLACEHOLDERS = {
    "password", "passwd", "secret", "token", "your-token", "your_token", "yourpassword",
    "changeme", "example", "placeholder", "redacted", "none", "null", "true", "false", "0", "1",
    "xxxxxxxx", "********",
}

SKIP_DIRECTORIES = {".git", "build", "exec", "install", "out", "__pycache__", ".vs", ".vscode", ".idea"}
SKIP_EXTENSIONS = {
    ".exe", ".dll", ".a", ".lib", ".obj", ".o", ".pdb", ".ilk", ".zip", ".7z", ".tar", ".gz",
    ".ttf", ".otf", ".png", ".jpg", ".jpeg", ".gif", ".ico", ".pdf", ".woff", ".woff2",
}
SKIP_FILES = {"tools/scan_secrets.py", ".githooks/pre-push"}

ALLOW_MARKER = "scan_secrets:allow"


def tracked_files(root):
    try:
        output = subprocess.check_output(["git", "-C", root, "ls-files", "-z"])
    except (OSError, subprocess.CalledProcessError) as error:
        print("scan_secrets: cannot list tracked files: %s" % error, file=sys.stderr)
        return []
    return [name for name in output.decode("utf-8", "replace").split("\0") if name]


def looks_binary(path):
    try:
        with open(path, "rb") as handle:
            return b"\0" in handle.read(4096)
    except OSError:
        return True


def is_placeholder(value):
    text = value.strip().strip("'\"").lower()
    if text in PLACEHOLDERS:
        return True
    if text.startswith(("<", "${", "$(", "%", "{{")):
        return True
    if set(text) <= {"*", "x", "-", "_", ".", " "}:
        return True
    if text.startswith("your") or text.endswith("_here"):  # "your-token-here"
        return True
    return False


def masked(value):
    if len(value) <= 8:
        return "*" * len(value)
    return "%s...%s (%d chars)" % (value[:4], "*" * 4, len(value))


def scan_text(path, label, findings):
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as handle:
            lines = handle.readlines()
    except OSError:
        return
    for number, line in enumerate(lines, 1):
        if ALLOW_MARKER in line:
            continue
        for name, pattern in RULES:
            match = pattern.search(line)
            if match is None:
                continue
            value = match.group(1) if name == "generic-secret" else match.group(0)
            if name == "generic-secret" and is_placeholder(value):
                continue
            findings.append((label, number, name, masked(value)))


def scan_tree(root, findings, files=None):
    if files is None:
        files = []
        for base, directories, names in os.walk(root):
            directories[:] = [d for d in directories if d not in SKIP_DIRECTORIES]
            for name in names:
                files.append(os.path.relpath(os.path.join(base, name), root))
    for relative in files:
        if relative in SKIP_FILES:
            continue
        if os.path.splitext(relative)[1].lower() in SKIP_EXTENSIONS:
            continue
        full = os.path.join(root, relative)
        if not os.path.isfile(full) or looks_binary(full):
            continue
        scan_text(full, relative.replace("\\", "/"), findings)


def scan_history(root, findings):
    """Every added line of every commit; a secret removed later is still published."""
    try:
        output = subprocess.check_output(
            ["git", "-C", root, "log", "--all", "-p", "--pretty=format:commit %H"], stderr=subprocess.DEVNULL
        )
    except (OSError, subprocess.CalledProcessError) as error:
        print("scan_secrets: cannot read history: %s" % error, file=sys.stderr)
        return
    text = output.decode("utf-8", "replace")
    for name, pattern in RULES:
        match = pattern.search(text)
        if match is None:
            continue
        value = match.group(1) if name == "generic-secret" else match.group(0)
        if name == "generic-secret" and is_placeholder(value):
            continue
        findings.append(("<git history>", 0, name, masked(value)))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default=None, help="repository root (default: this script's parent)")
    parser.add_argument("--path", default=None, help="scan this directory instead of tracked files")
    parser.add_argument("--history", action="store_true", help="also scan every commit")
    args = parser.parse_args()

    default_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    root = args.root or default_root
    findings = []

    if args.path:
        scan_tree(os.path.abspath(args.path), findings)
    else:
        scan_tree(root, findings, tracked_files(root))
    if args.history:
        scan_history(root, findings)

    if not findings:
        print("scan_secrets: clean (%d rule%s)" % (len(RULES), "" if len(RULES) == 1 else "s"))
        return 0

    print("scan_secrets: %d finding(s)" % len(findings), file=sys.stderr)
    for path, line, name, value in findings:
        location = path if line == 0 else "%s:%d" % (path, line)
        print("  %s  [%s] %s" % (location, name, value), file=sys.stderr)
    print(
        "\nRemove the value, rotate it if it was ever real, and re-check. "
        "Documentation may show a placeholder with a `scan_secrets:allow` marker on the same line.",
        file=sys.stderr,
    )
    return 1


if __name__ == "__main__":
    sys.exit(main())
