// Dynamic loader for the V2 facade.
//
// Resolves exactly one symbol from the shared library: the API table. Everything else is reached
// through that table, so a missing or mismatched library fails fast and with a clear message
// instead of crashing at an arbitrary call site.

#include "distimgui_api_table.h"

#include "dist/distimgui_module.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace
{
void* g_library = nullptr;
const DistImguiApi* g_table = nullptr;

const char* DefaultLibraryName()
{
#if defined(_WIN32)
    return "libdist_imgui.dll";
#else
    return "libdist_imgui.so";
#endif
}

const char* LibraryPath()
{
    const char* from_env = std::getenv("DISTIMGUI_LIBRARY");
    return from_env != nullptr ? from_env : DefaultLibraryName();
}

void* OpenLibrary(const char* path)
{
#if defined(_WIN32)
    return reinterpret_cast<void*>(LoadLibraryA(path));
#else
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
}

void* ResolveSymbol(void* library, const char* name)
{
#if defined(_WIN32)
    return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(library), name));
#else
    return dlsym(library, name);
#endif
}

void* g_table_getter = nullptr;
}  // namespace

extern "C" int distimgui_dynamic_load_expected(const char* path, const char* expected_hash)
{
    if (g_table != nullptr)
    {
        return 0;
    }

    const char* library_path = path != nullptr && path[0] != '\0' ? path : LibraryPath();
    g_library = OpenLibrary(library_path);
    if (g_library == nullptr)
    {
        std::fprintf(stderr, "distimgui: cannot load '%s'\n", library_path);
        return 1;
    }

    g_table_getter = ResolveSymbol(g_library, "distimgui_api_table");
    if (g_table_getter == nullptr)
    {
        std::fprintf(stderr, "distimgui: '%s' does not export distimgui_api_table\n", library_path);
        return 2;
    }
    const DistImguiApi* (*getter)() = reinterpret_cast<const DistImguiApi* (*)()>(g_table_getter);
    g_table = getter();
    if (g_table == nullptr)
    {
        std::fprintf(stderr, "distimgui: distimgui_api_table() returned null\n");
        return 3;
    }

    // ABI check: the facade was generated from the same headers, so the hashes must agree.
    const char* (*hash_getter)() = reinterpret_cast<const char* (*)()>(ResolveSymbol(g_library, "distimgui_abi_hash"));
    if (hash_getter == nullptr)
    {
        std::fprintf(stderr, "distimgui: '%s' does not export distimgui_abi_hash\n", library_path);
        return 4;
    }
    const char* actual = hash_getter();
    if (actual == nullptr || std::strcmp(actual, expected_hash) != 0)
    {
        std::fprintf(stderr, "distimgui: ABI mismatch\n  expected %s\n  actual   %s\n", expected_hash, actual != nullptr ? actual : "(null)");
        return 5;
    }

    return 0;
}

extern "C" int distimgui_dynamic_load(const char* path)
{
    return distimgui_dynamic_load_expected(path, DISTIMGUI_FACADE_ABI_HASH);
}

extern "C" const DistImguiApi* distimgui_api_table(void)
{
    if (g_table == nullptr)
    {
        const int status = distimgui_dynamic_load(nullptr);
        if (status != 0)
        {
            std::fprintf(stderr, "distimgui: the library failed to load (status %d)\n", status);
            std::abort();
        }
    }
    return g_table;
}

extern "C" unsigned distimgui_api_count(void)
{
    return DISTIMGUI_FACADE_ENTRY_COUNT;
}
