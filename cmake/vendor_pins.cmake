# Pinned third-party sources for DISTIMGUI_VENDOR_MODE=download (ADR 0014).
#
# The hash is of the archive the URL returns, so a moved tag or a changed mirror is detected before
# anything is extracted. Update this file together with third_party/*/VENDOR.md and vendor.lock.
#
# Format: DISTIMGUI_VENDOR_<LIB>_{URL,SHA256}

set(DISTIMGUI_VENDOR_IMGUI_URL
    "https://github.com/ocornut/imgui/archive/144727fad6ded3055d388dadc4072c9c25ee1891.zip")
set(DISTIMGUI_VENDOR_IMGUI_SHA256
    "a246cf3d961e295d2a1ab0c46fbe98fddbc10c594a6b49890d5b37789f630fe8")

set(DISTIMGUI_VENDOR_IMPLOT_URL
    "https://github.com/epezent/implot/archive/819f200639455a58b6b3d4156b70e4271aeb2d00.zip")
set(DISTIMGUI_VENDOR_IMPLOT_SHA256
    "b4e1ecd3fffea6acca5e9e80060200dfad64e0e686849e41881ae74319a35921")

set(DISTIMGUI_VENDOR_IMPLOT3D_URL
    "https://github.com/brenocq/implot3d/archive/dc53089543240d167bee1740604e32ed7061e8c6.zip")
set(DISTIMGUI_VENDOR_IMPLOT3D_SHA256
    "67aca2611b43f5eaad15d64286dcc911fb807605fbc0ead15299eae087172a7a")
