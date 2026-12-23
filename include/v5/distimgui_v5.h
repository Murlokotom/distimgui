#pragma once

/**
 * V5 entry points: the runtime is linked into the executable, peripheral modules are plugins.
 * Call distimgui_v5_load() before touching any peripheral module (fonts, renderers, platform,
 * external libraries). Dear ImGui itself is linked normally and needs no call.
 */

#ifdef __cplusplus
extern "C"
{
#endif

    /* Loads every configured module from `directory` (null = beside the executable), verifies the
     * ABI hash of each and binds the dist/* entry points. Returns 0 on success. */
    int distimgui_v5_load(const char* directory);

#ifdef __cplusplus
}
#endif
