// V5 loader: the runtime is linked statically into the executable, the peripheral modules are
// loaded as plugins.
//
// Windows cannot satisfy a two-way link between an executable and a DLL, so the direction is made
// explicit: the executable exports the Dear ImGui symbols (the DLLs import them from there), and
// the executable resolves the modules' own entry points at run time. Those entry points are the
// project's dist/* functions, which have C linkage; the generated bindings table gives their names.

#include "distimgui_api_table.h"

#include "dist/distimgui_module.h"
#include "v5/distimgui_v5.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#ifndef DISTIMGUI_V5_MODULES
#define DISTIMGUI_V5_MODULES ""
#endif

namespace
{
DistImguiApi g_table = {};
bool g_loaded = false;

std::vector<std::string> SplitModules()
{
    std::vector<std::string> names;
    const std::string list = DISTIMGUI_V5_MODULES;
    size_t start = 0;
    while (start <= list.size())
    {
        const size_t separator = list.find(',', start);
        const size_t end = separator == std::string::npos ? list.size() : separator;
        if (end > start)
        {
            names.emplace_back(list.substr(start, end - start));
        }
        if (separator == std::string::npos)
        {
            break;
        }
        start = separator + 1;
    }
    return names;
}

void* OpenLibrary(const std::string& path)
{
#if defined(_WIN32)
    return reinterpret_cast<void*>(LoadLibraryA(path.c_str()));
#else
    return dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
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
}  // namespace

extern "C" int distimgui_v5_load(const char* directory)
{
    if (g_loaded)
    {
        return 0;
    }

    const std::string prefix = directory != nullptr ? std::string(directory) + "/" : std::string();
    const std::vector<std::string> modules = SplitModules();
    if (modules.empty())
    {
        std::fprintf(stderr, "distimgui: no modules configured (DISTIMGUI_V5_MODULES)\n");
        return 1;
    }

    unsigned binding_count = 0;
    const DistImguiBinding* bindings = distimgui_api_bindings(&binding_count);

    void* libraries[64] = {};
    size_t library_count = 0;

    for (const std::string& module : modules)
    {
        const std::string path = prefix + module;
        void* library = OpenLibrary(path);
        if (library == nullptr)
        {
            std::fprintf(stderr, "distimgui: cannot load '%s'\n", path.c_str());
            return 2;
        }
        if (library_count < 64)
        {
            libraries[library_count++] = library;
        }

        // The module must have been built from the same headers.
        const char* (*hash_getter)() = reinterpret_cast<const char* (*)()>(ResolveSymbol(library, "distimgui_abi_hash"));
        if (hash_getter == nullptr)
        {
            std::fprintf(stderr, "distimgui: '%s' exports no distimgui_abi_hash\n", path.c_str());
            return 3;
        }
        const char* actual = hash_getter();
        if (actual == nullptr || std::strcmp(actual, DISTIMGUI_FACADE_ABI_HASH) != 0)
        {
            std::fprintf(stderr,
                         "distimgui: ABI mismatch in '%s'\n  expected %s\n  actual   %s\n",
                         path.c_str(),
                         DISTIMGUI_FACADE_ABI_HASH,
                         actual != nullptr ? actual : "(null)");
            return 4;
        }
    }

    // Fill the table: every binding is looked up in every library until it is found.
    unsigned unresolved = 0;
    for (unsigned index = 0; index < binding_count; index++)
    {
        void* symbol = nullptr;
        for (size_t library_index = 0; library_index < library_count && symbol == nullptr; library_index++)
        {
            symbol = ResolveSymbol(libraries[library_index], bindings[index].name);
        }
        if (symbol == nullptr)
        {
            std::fprintf(stderr, "distimgui: unresolved symbol '%s'\n", bindings[index].name);
            unresolved++;
            continue;
        }
        reinterpret_cast<void**>(&g_table)[bindings[index].slot] = symbol;
    }

    if (unresolved > 0)
    {
        std::fprintf(stderr, "distimgui: %u unresolved symbol(s)\n", unresolved);
        return 5;
    }

    g_loaded = true;
    return 0;
}

extern "C" const DistImguiApi* distimgui_api_table(void)
{
    return &g_table;
}

extern "C" unsigned distimgui_api_count(void)
{
    return DISTIMGUI_FACADE_ENTRY_COUNT;
}
