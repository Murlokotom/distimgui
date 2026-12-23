#pragma once

/**
 * Common module contract. Every functional module exposes an info function returning
 * a pointer to a static distimgui_module_info.
 *
 * See doc/02-abi-contract.md.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* Contract revision. Bump on any change to the ABI contract in doc/02-abi-contract.md. */
#define DISTIMGUI_ABI_VERSION 1u

    typedef struct distimgui_module_info
    {
        const char* name;
        const char* version;
        const char* abi_hash; /* 64 lowercase hex chars, see doc/02-abi-contract.md section 7 */
    } distimgui_module_info;

    /* Provided by the dist_imgui_abi library, linked into every module. */
    const char* distimgui_abi_hash(void);
    uint32_t distimgui_abi_version(void);
    const char* distimgui_build_profile(void);

#ifdef __cplusplus
}
#endif
