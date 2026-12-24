# Versions the compatibility matrix proves (ADR 0013, doc/14-compatibility-matrix.md).
#
# Each entry is "tag|archive-url|sha256". The first and last entry should sit at the ends of the
# range declared by DISTIMGUI_IMGUI_MIN/MAX; at least one entry must be the pinned vendored tag.
#
# The archives are the upstream ones; only imgui.h and the sources come from them, so the matrix
# needs no changes to this repository.

set(DISTIMGUI_COMPAT_MATRIX
    "v1.92.1-docking|https://github.com/ocornut/imgui/archive/refs/tags/v1.92.1-docking.zip|d40c576dad5abcba71329ade529396bdf4f9ccb28049ea883d518faa82fbda20"
    "v1.92.9b-docking|https://github.com/ocornut/imgui/archive/refs/tags/v1.92.9b-docking.zip|0434445157a575f452ff0f2d1681fdd90ea8939e0c6983e6f8e47c51fba1bccd"
    "v1.93.1-docking|https://github.com/ocornut/imgui/archive/144727fad6ded3055d388dadc4072c9c25ee1891.zip|a246cf3d961e295d2a1ab0c46fbe98fddbc10c594a6b49890d5b37789f630fe8"
)
