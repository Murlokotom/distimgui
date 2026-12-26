# 13. C++ standards

- The public C and header contract compiles at **C++11** (`header_contract` test).
- The default build standard is **C++20** (`DISTIMGUI_CXX_STANDARD=20`).
- Shared builds and plugin modes require **C++17 or newer**; `SINGLE_STATIC` may be built at the
  C++11 floor.
- `STATIC`/`SHARED` plugins are compiled with the host package's C++ standard (at least C++17);
  `IPLUGIN` plugins use C++17 independently.
- The standard-library broker helper header compiles as C++17 and newer.
- `distimgui::Runner` and `distimgui::client::Call` are header-only C++11 helpers in `include/sdk/`.
