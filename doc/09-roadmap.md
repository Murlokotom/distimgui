# 09. Roadmap and follow-up ideas

The build system rewrite completed the orthogonal options (`SINGLE_STATIC`, `SINGLE_SHARED`,
`SEPARATED_SHARED`, `INCLUDE_IMPLOT`, `INCLUDE_IMPLOT3D`, `BACKEND`, `BACKEND_PLUGIN`,
`FONT_PLUGIN`, `IPLUGIN_SUPPORT`, `EXAMPLE`, source directories, cache directory), configuration-
addressed build directories, and three-mode plugin repositories.

Follow-up ideas (not part of the current contract):

- additional backend implementations for the recognized names (`DX12_WIN32`, `OPENGL3_WIN32`,
  `OPENGL2_GLFW`);
- `SINGLE_STATIC` hosting of unisolated backend/font plugins (would require exporting the runtime
  or a different composition model);
- automated plugin-repository CI against a freshly installed package;
- performance profiling and telemetry harnesses on top of the new runtime API.
