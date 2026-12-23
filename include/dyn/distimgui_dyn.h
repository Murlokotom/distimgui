#pragma once

/**
 * Entry points of the V2 dynamic facade.
 * In other variants these calls are not needed: modules are linked normally.
 */

#ifdef __cplusplus
extern "C"
{
#endif

    /* Loads the shared library and verifies the ABI hash. Pass null to use DISTIMGUI_LIBRARY or
     * the platform default name. Returns 0 on success. */
    int distimgui_dynamic_load(const char* path);

    /* Same, but compares against an explicit hash. Used by tests to prove that a mismatch is
     * refused; production code calls distimgui_dynamic_load(). */
    int distimgui_dynamic_load_expected(const char* path, const char* expected_hash);

#ifdef __cplusplus
}
#endif
