#pragma once

/**
 * Module identity and compatibility (ADR 0013).
 *
 * Every functional module publishes one `distimgui_module_info`. The structure answers two
 * different questions, which must not be confused:
 *
 *   - **What is this binary?** `module_id`, `module_version`, `abi_hash`, `built_imgui_version`
 *     and the build fingerprint. These describe the bytes that are loaded. A binary is compatible
 *     with exactly one Dear ImGui build: the layout of `ImGuiContext` is not stable across versions,
 *     so a mismatch is always fatal (DISTIMGUI_COMPAT_EXACT).
 *   - **What is this source allowed to be built against?** `compat[]` declares a version range per
 *     dependency. It is checked when the module is *compiled* (a generated header turns a violation
 *     into `#error`), and the loader can re-check it at run time as a weaker policy.
 *
 * A module built against Dear ImGui 1.91 and loaded into an application built against 1.93 is still
 * rejected under the exact policy: the range says "rebuild me against 1.91..1.93", not "I work with
 * any 1.x at run time". Full run-time isolation of different Dear ImGui contexts is a separate,
 * future design (a pure C-ABI widget protocol); see ADR 0013.
 *
 * See doc/02-abi-contract.md and doc/12-module-identity-and-compatibility.md.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* Contract revision. Bump on any change to the ABI contract in doc/02-abi-contract.md. */
#define DISTIMGUI_ABI_VERSION 2u

/* Version packing matches IMGUI_VERSION_NUM: major * 10000 + minor * 100 + patch. */
#define DISTIMGUI_VERSION(major, minor, patch) ((uint32_t)((major) * 10000u + (minor) * 100u + (patch)))
#define DISTIMGUI_VERSION_MAJOR(version) ((version) / 10000u)
#define DISTIMGUI_VERSION_MINOR(version) (((version) / 100u) % 100u)
#define DISTIMGUI_VERSION_PATCH(version) ((version) % 100u)

    /* Feature bits used by distimgui_compat.requires / .forbids. */
#define DISTIMGUI_FEATURE_DOCKING 1u
#define DISTIMGUI_FEATURE_VIEWPORTS 2u
#define DISTIMGUI_FEATURE_OBSOLETE_API 4u
#define DISTIMGUI_FEATURE_DEMO 8u
#define DISTIMGUI_FEATURE_FREETYPE 16u

    /* Build fingerprint bits. A plugin built with a different value is a different binary. */
#define DISTIMGUI_BUILD_SHARED 1u
#define DISTIMGUI_BUILD_DEBUG 2u
#define DISTIMGUI_BUILD_SANITIZERS 4u
#define DISTIMGUI_BUILD_32BIT 8u

    typedef struct distimgui_compat
    {
        const char* dependency;     /* "imgui", "implot", "implot3d", "distimgui" */
        uint32_t min_version;       /* inclusive */
        uint32_t max_version;       /* inclusive */
        uint32_t min_api;           /* inclusive, ABI contract revision */
        uint32_t max_api;           /* inclusive */
        uint32_t requires_features; /* DISTIMGUI_FEATURE_* the dependency must provide */
        uint32_t forbids_features;  /* DISTIMGUI_FEATURE_* the dependency must not provide */
    } distimgui_compat;

    typedef struct distimgui_capability
    {
        const char* key;   /* "renderer.api", "fonts.rasterizer", "window.system" */
        const char* value; /* "opengl3", "stb", "glfw" */
    } distimgui_capability;

    typedef struct distimgui_module_info
    {
        uint32_t struct_size;         /* sizeof(distimgui_module_info), for forward-compatible readers */
        const char* module_id;        /* stable reverse-DNS id: "distimgui.renderer.gl3" */
        const char* display_name;     /* human-readable: "OpenGL 3 renderer" */
        const char* module_version;   /* semver of the module, independent of Dear ImGui */
        const char* builder;          /* "distimgui" */
        const char* abi_hash;         /* 64 lowercase hex characters, doc/02-abi-contract.md section 7 */
        uint32_t abi_version;         /* DISTIMGUI_ABI_VERSION the binary was built with */
        uint32_t built_imgui_version; /* IMGUI_VERSION_NUM the binary was built against */
        uint32_t build_flags;         /* DISTIMGUI_BUILD_* */
        uint32_t cxx_standard;        /* 11, 14, 17 or 20 */
        const char* compiler;         /* "gcc 16.2.0" / "clang 19.1.0" */
        const distimgui_compat* compat;
        uint32_t compat_count;
        const distimgui_capability* capabilities;
        uint32_t capability_count;
    } distimgui_module_info;

    /* What the host is: passed to a module's self-check so it can judge a host at run time. */
    typedef struct distimgui_host_env
    {
        uint32_t struct_size;
        uint32_t abi_version;
        uint32_t imgui_version;
        uint32_t features;
        uint32_t cxx_standard;
        const char* abi_hash;
    } distimgui_host_env;

    /* Well-known getter exported by every shared module: the same pointer as
     * distimgui_info_<name>(). Static modules and the monolithic bundle keep the per-name function,
     * and the bundle also exports this one. */
    const distimgui_module_info* distimgui_module_identity(void);

    /* Provided by the dist_imgui_abi library, linked into every module. */
    const char* distimgui_abi_hash(void);
    uint32_t distimgui_abi_version(void);
    const char* distimgui_build_profile(void);
    /* IMGUI_VERSION_NUM of the Dear ImGui the caller was compiled against. */
    uint32_t distimgui_imgui_version(void);
    /* DISTIMGUI_FEATURE_* bits the caller was compiled with. */
    uint32_t distimgui_host_features(void);

    /* 0 when `version` lies in [min_version, max_version] and `api` in [min_api, max_api] and the
     * feature requirements hold. Used by generated self-checks and by the loader. */
    int distimgui_compat_check(const distimgui_compat* compat, uint32_t version, uint32_t api, uint32_t features, const char** reason);

#ifdef __cplusplus
}
#endif
