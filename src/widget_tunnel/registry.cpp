#include "tunnel/distimgui_tunnel.h"

#include <cstring>
#include <string>
#include <vector>

/**
 * The registry behind the tunnel (ADR 0012).
 *
 * A module publishes a table of entries; the registry finds an entry by (module, name) and calls its
 * adapter. Neither the registry nor the client knows what the function means, so a custom widget
 * library is just another table (S8-5).
 */

namespace
{
struct ModuleTable
{
    std::string name;
    const distimgui_tunnel_entry* entries;
    uint32_t count;
};

std::vector<ModuleTable>& Tables()
{
    static std::vector<ModuleTable> tables;
    return tables;
}

const ModuleTable* FindModule(const char* module)
{
    if (module == nullptr)
    {
        return nullptr;
    }
    for (const ModuleTable& table : Tables())
    {
        if (table.name == module)
        {
            return &table;
        }
    }
    return nullptr;
}

const distimgui_tunnel_entry* FindEntry(const char* module, const char* function)
{
    const ModuleTable* table = FindModule(module);
    if (table == nullptr || function == nullptr)
    {
        return nullptr;
    }
    for (uint32_t i = 0; i < table->count; i++)
    {
        if (std::strcmp(table->entries[i].name, function) == 0)
        {
            return &table->entries[i];
        }
    }
    return nullptr;
}
}  // namespace

extern "C" void distimgui_tunnel_register_module(const char* module, const distimgui_tunnel_entry* entries, uint32_t count)
{
    if (module == nullptr || entries == nullptr || count == 0)
    {
        return;
    }
    for (ModuleTable& table : Tables())
    {
        if (table.name == module)
        {
            // Re-registration replaces the table: a reloaded module brings fresh code pointers.
            table.entries = entries;
            table.count = count;
            return;
        }
    }
    Tables().push_back(ModuleTable{module, entries, count});
}

extern "C" void distimgui_tunnel_unregister_module(const char* module)
{
    if (module == nullptr)
    {
        return;
    }
    std::vector<ModuleTable>& tables = Tables();
    for (std::size_t i = 0; i < tables.size();)
    {
        if (tables[i].name == module)
        {
            tables.erase(tables.begin() + static_cast<std::ptrdiff_t>(i));
        }
        else
        {
            i++;
        }
    }
}

extern "C" int distimgui_tunnel_dispatch(const char* module, const char* function, distimgui_arg* args, uint32_t count, int* result)
{
    const ModuleTable* table = FindModule(module);
    if (table == nullptr || function == nullptr)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }

    // Overloads share a name: try each entry in order. An adapter validates the whole argument list
    // before it calls Dear ImGui, so a rejected candidate has no side effects.
    bool found = false;
    int last_error = DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    for (uint32_t i = 0; i < table->count; i++)
    {
        const distimgui_tunnel_entry& entry = table->entries[i];
        if (std::strcmp(entry.name, function) != 0)
        {
            continue;
        }
        found = true;
        const int code = entry.adapter(args, count, result);
        if (code == DISTIMGUI_CALL_OK)
        {
            return DISTIMGUI_CALL_OK;
        }
        last_error = code;
    }
    return found ? last_error : DISTIMGUI_CALL_UNKNOWN_FUNCTION;
}

extern "C" int distimgui_tunnel_describe(const char* module, const char* function, distimgui_signature* out)
{
    const distimgui_tunnel_entry* entry = FindEntry(module, function);
    if (entry == nullptr || out == nullptr)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }
    out->module = module;
    out->function = entry->name;
    out->min_args = entry->min_args;
    out->max_args = entry->max_args;
    out->returns = entry->returns;
    out->kinds = entry->kinds;
    return DISTIMGUI_CALL_OK;
}

extern "C" void distimgui_tunnel_install(void)
{
    distimgui_call_set_backend(&distimgui_tunnel_dispatch, &distimgui_tunnel_describe);
}
