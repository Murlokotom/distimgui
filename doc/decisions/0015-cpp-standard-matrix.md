# 0015. C++ standard matrix

- Status: accepted (updated for the option-based build system)

## Decision

The public C/header contract compiles at C++11. The default build standard is C++20
(`DISTIMGUI_CXX_STANDARD=20`). Shared packing modes and plugin modes require C++17 or newer.
`STATIC`/`SHARED` plugins are built with the host package's standard (at least C++17); `IPLUGIN`
plugins use C++17 independently.
