#include "dist/distimgui_module.h"

#include <cstdio>

/**
 * Compatibility evaluation shared by generated self-checks, the loader and the identity test
 * (ADR 0013). The rule is deliberately simple and total: a null compat entry is never valid, because
 * "no declaration" must not mean "anything goes".
 */

namespace
{
void SetReason(const char** reason, const char* text)
{
    if (reason != nullptr)
    {
        *reason = text;
    }
}

bool HasAll(uint32_t value, uint32_t required)
{
    return (value & required) == required;
}

bool HasNone(uint32_t value, uint32_t forbidden)
{
    return (value & forbidden) == 0;
}
}  // namespace

extern "C" int distimgui_compat_check(const distimgui_compat* compat, uint32_t version, uint32_t api, uint32_t features, const char** reason)
{
    if (compat == nullptr)
    {
        SetReason(reason, "no compatibility declaration");
        return 1;
    }
    if (version < compat->min_version || version > compat->max_version)
    {
        SetReason(reason, "dependency version is outside the declared range");
        return 2;
    }
    if (api < compat->min_api || api > compat->max_api)
    {
        SetReason(reason, "ABI contract revision is outside the declared range");
        return 3;
    }
    if (!HasAll(features, compat->requires_features))
    {
        SetReason(reason, "dependency lacks a required feature");
        return 4;
    }
    if (!HasNone(features, compat->forbids_features))
    {
        SetReason(reason, "dependency has a forbidden feature");
        return 5;
    }
    SetReason(reason, nullptr);
    return 0;
}
