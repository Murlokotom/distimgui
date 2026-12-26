# 08. Risks and mitigations

| Risk | Impact | Mitigation |
|---|---|---|
| Two copies of Dear ImGui in one process | Broken context, allocator and fonts | Single runtime owner; only isolated plugins may have private state; plugin CMake validates modes |
| Compiler/CRT mismatch between host and STATIC/SHARED plugin | C++ ABI corruption | Package exports compiler ID/version and ABI hash; plugin CMake rejects mismatches; SHARED rejected on SINGLE_STATIC |
| Static archive registration objects dropped by the linker | Missing fonts/backend | Interface `--undefined`/`-u` link options force registrar objects out of the archive |
| ABI drift from a different Dear ImGui version | Crashes/mismatched structs | ABI hash and version check; minimum 1.93.1; pinned archive hashes |
| Missing network/source directory | Configure failure | `IMGUI_DIR`/`IMPLOT_DIR`/`IMPLOT3D_DIR` override; `CACHE_DIR` reuse; clear validation errors |
| Backend unavailable on a platform | Empty backend at runtime | Configure warns/ignores unavailable backends and fails if none is usable |
| Plugin crash in-process | Host crash (IPLUGIN mode) | Broker process for isolated plugins; broker crash/restart test |
| Headless CI has no display | Example smoke fails | Run tests under Xvfb on Linux; null backend is used by all unit/golden tests |
