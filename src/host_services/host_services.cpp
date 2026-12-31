#include "imgui.h"
#include "imgui_internal.h"

#include "dist/distimgui_texture.h"
#include "host/distimgui_draw_data.h"
#include "host/distimgui_host.h"
#include "host/distimgui_host_services.h"
#include "host/distimgui_imgui_abi.h"
#include "host/distimgui_imgui_function_table.h"
#include "host/distimgui_ui_tunnel.h"
#include "loader/distimgui_loader.h"
#include "tunnel/distimgui_tunnel.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * Host side of the isolated plugin contract (ADR 0018).
 *
 * Every function here is a thin, bounds-checked adapter over Dear ImGui. The plugin never sees an
 * ImGui type; it receives opaque ids and plain numbers, and the host keeps ownership of everything
 * that lives in the ImGui heap.
 */

extern "C" const distimgui_ui_tunnel* distimgui_host_ui_tunnel(void);

namespace
{
distimgui_render_caps g_caps = {};

std::vector<ImTextureData*> g_pending_destroy;

/* Source pixel format of every live host texture. Dear ImGui and every renderer backend consume
 * RGBA8, so texture_create/update convert the caller's pixels and keep the original format here
 * for later updates. */
struct HostTextureMeta
{
    uint32_t format = 0;
    uint32_t width = 0;
    uint32_t height = 0;
};
std::unordered_map<ImTextureData*, HostTextureMeta> g_texture_meta;

void ResetCaps()
{
    g_caps = distimgui_render_caps();
    g_caps.struct_size = sizeof(g_caps);
    std::snprintf(g_caps.backend, sizeof(g_caps.backend), "%s", "unknown");
    g_caps.pixel_formats = DISTIMGUI_TEXTURE_ALL_FORMATS;
    g_caps.max_texture_size = 16384u;
    g_caps.native_texture_kind = DISTIMGUI_NATIVE_TEXTURE_NONE;
    g_caps.flags = 0u;
}

void EnsureInit()
{
    if (g_caps.struct_size == 0)
    {
        ResetCaps();
    }
}

ImTextureData* TextureFromId(distimgui_texture_id id)
{
    return reinterpret_cast<ImTextureData*>(static_cast<uintptr_t>(id));
}

int BytesPerPixel(uint32_t format)
{
    return static_cast<int>(distimgui_texture_format_bytes_per_pixel(format));
}

bool HasWindow()
{
    return ImGui::GetCurrentContext() != nullptr && ImGui::GetCurrentWindow() != nullptr;
}

ImDrawList* DrawList()
{
    return HasWindow() ? ImGui::GetWindowDrawList() : nullptr;
}

/* ------------------------------------------------------------------ memory, log, tunnel */

void* HostAlloc(void* /*user*/, uint32_t size, uint32_t /*alignment*/)
{
    return size != 0 ? IM_ALLOC(size) : nullptr;
}

void HostFree(void* /*user*/, void* ptr)
{
    if (ptr != nullptr)
    {
        IM_FREE(ptr);
    }
}

void HostLog(void* /*user*/, int32_t level, const char* text, uint32_t len)
{
    static const char* const kNames[] = {"debug", "info", "warn", "error"};
    const char* name = (level >= 0 && level <= 3) ? kNames[level] : "log";
    std::fprintf(stderr, "[plugin:%s] %.*s\n", name, static_cast<int>(len), text != nullptr ? text : "");
}

int32_t HostTunnelRegister(void* /*user*/, const char* module, const distimgui_tunnel_entry* entries, uint32_t count)
{
    if (module == nullptr || entries == nullptr || count == 0)
    {
        return 1;
    }
    distimgui_tunnel_register_module(module, entries, count);
    distimgui_tunnel_install();
    return 0;
}

void HostGetRenderCaps(void* /*user*/, distimgui_render_caps* out_caps)
{
    EnsureInit();
    if (out_caps == nullptr)
    {
        return;
    }
    const uint32_t size = out_caps->struct_size != 0 ? out_caps->struct_size : sizeof(*out_caps);
    std::memcpy(out_caps, &g_caps, size < sizeof(g_caps) ? size : sizeof(g_caps));
    out_caps->backend[sizeof(out_caps->backend) - 1] = '\0';
}

/* ------------------------------------------------------------------ widget host */

int32_t HostInvisibleButton(void* /*user*/, const char* id, float width, float height, int32_t* hovered, int32_t* held, int32_t* clicked)
{
    int32_t hovered_value = 0;
    int32_t held_value = 0;
    int32_t clicked_value = 0;
    if (HasWindow() && id != nullptr)
    {
        clicked_value = ImGui::InvisibleButton(id, ImVec2(width, height)) ? 1 : 0;
        hovered_value = ImGui::IsItemHovered() ? 1 : 0;
        held_value = ImGui::IsItemActive() ? 1 : 0;
    }
    if (hovered != nullptr)
    {
        *hovered = hovered_value;
    }
    if (held != nullptr)
    {
        *held = held_value;
    }
    if (clicked != nullptr)
    {
        *clicked = clicked_value;
    }
    return clicked_value;
}

int32_t HostIsItemHovered(void* /*user*/)
{
    return HasWindow() && ImGui::IsItemHovered() ? 1 : 0;
}

int32_t HostIsItemActive(void* /*user*/)
{
    return HasWindow() && ImGui::IsItemActive() ? 1 : 0;
}

void HostGetCursorScreenPos(void* /*user*/, float* x, float* y)
{
    const ImVec2 pos = HasWindow() ? ImGui::GetCursorScreenPos() : ImVec2(0.0f, 0.0f);
    if (x != nullptr)
    {
        *x = pos.x;
    }
    if (y != nullptr)
    {
        *y = pos.y;
    }
}

void HostGetContentRegionAvail(void* /*user*/, float* width, float* height)
{
    const ImVec2 size = HasWindow() ? ImGui::GetContentRegionAvail() : ImVec2(0.0f, 0.0f);
    if (width != nullptr)
    {
        *width = size.x;
    }
    if (height != nullptr)
    {
        *height = size.y;
    }
}

void HostCalcTextSize(void* /*user*/, const char* text, uint32_t len, float* width, float* height)
{
    ImVec2 size(0.0f, 0.0f);
    if (text != nullptr && ImGui::GetCurrentContext() != nullptr)
    {
        size = ImGui::CalcTextSize(text, text + len);
    }
    if (width != nullptr)
    {
        *width = size.x;
    }
    if (height != nullptr)
    {
        *height = size.y;
    }
}

float HostGetFrameHeight(void* /*user*/)
{
    return ImGui::GetCurrentContext() != nullptr ? ImGui::GetFrameHeight() : 0.0f;
}

uint32_t HostColorU32(void* /*user*/, const float rgba[4])
{
    if (rgba == nullptr)
    {
        return 0;
    }
    return ImGui::GetColorU32(ImVec4(rgba[0], rgba[1], rgba[2], rgba[3]));
}

void HostDummy(void* /*user*/, float width, float height)
{
    if (HasWindow())
    {
        ImGui::Dummy(ImVec2(width, height));
    }
}

/* ------------------------------------------------------------------ drawing */

void HostDrawRectFilled(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float rounding)
{
    if (ImDrawList* draw = DrawList())
    {
        draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), col, rounding);
    }
}

void HostDrawRectFilledMultiColor(
    void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col_tl, uint32_t col_tr, uint32_t col_br, uint32_t col_bl)
{
    if (ImDrawList* draw = DrawList())
    {
        draw->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y1), col_tl, col_tr, col_br, col_bl);
    }
}

void HostDrawRect(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float rounding, float thickness)
{
    if (ImDrawList* draw = DrawList())
    {
        draw->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), col, rounding, ImDrawFlags_None, thickness);
    }
}

void HostDrawLine(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float thickness)
{
    if (ImDrawList* draw = DrawList())
    {
        draw->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), col, thickness);
    }
}

void HostDrawCircleFilled(void* /*user*/, float cx, float cy, float radius, uint32_t col, int32_t segments)
{
    if (ImDrawList* draw = DrawList())
    {
        draw->AddCircleFilled(ImVec2(cx, cy), radius, col, segments);
    }
}

void HostDrawText(void* /*user*/, float x, float y, uint32_t col, const char* text, uint32_t len)
{
    if (text == nullptr)
    {
        return;
    }
    if (ImDrawList* draw = DrawList())
    {
        draw->AddText(ImVec2(x, y), col, text, text + len);
    }
}

void HostDrawPathArcTo(void* /*user*/, float cx, float cy, float radius, float a_min, float a_max, int32_t segments)
{
    if (ImDrawList* draw = DrawList())
    {
        draw->PathArcTo(ImVec2(cx, cy), radius, a_min, a_max, segments);
    }
}

void HostDrawPathStroke(void* /*user*/, uint32_t col, int32_t flags, float thickness)
{
    if (ImDrawList* draw = DrawList())
    {
        draw->PathStroke(col, flags, thickness);
    }
}

void HostPushClipRect(void* /*user*/, float x0, float y0, float x1, float y1, int32_t intersect_with_current)
{
    if (ImDrawList* draw = DrawList())
    {
        draw->PushClipRect(ImVec2(x0, y0), ImVec2(x1, y1), intersect_with_current != 0);
    }
}

void HostPopClipRect(void* /*user*/)
{
    if (ImDrawList* draw = DrawList())
    {
        draw->PopClipRect();
    }
}

void HostDrawImage(
    void* /*user*/, distimgui_texture_id texture, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, uint32_t tint_col)
{
    ImDrawList* draw = DrawList();
    ImTextureData* tex = TextureFromId(texture);
    if (draw == nullptr || tex == nullptr)
    {
        return;
    }
    draw->AddImage(tex->GetTexRef(), ImVec2(x0, y0), ImVec2(x1, y1), ImVec2(u0, v0), ImVec2(u1, v1), tint_col);
}

/* ------------------------------------------------------------------ textures */

int32_t HostTextureCreate(void* /*user*/, const distimgui_texture_desc* desc, distimgui_texture_id* out_id)
{
    EnsureInit();
    if (out_id != nullptr)
    {
        *out_id = 0;
    }
    if (desc == nullptr || out_id == nullptr || desc->pixels == nullptr || desc->width == 0 || desc->height == 0)
    {
        return 1;
    }
    const int bpp = BytesPerPixel(desc->format);
    if (bpp == 0 || (g_caps.pixel_formats & desc->format) == 0)
    {
        return 2; /* format not supported by the host's renderer */
    }
    if (desc->width > g_caps.max_texture_size || desc->height > g_caps.max_texture_size)
    {
        return 3; /* too large */
    }
    const uint64_t expected = static_cast<uint64_t>(desc->width) * desc->height * static_cast<uint64_t>(bpp);
    if (desc->pixels_size != expected)
    {
        return 4; /* wrong byte count */
    }
    if (ImGui::GetCurrentContext() == nullptr)
    {
        return 5;
    }

    ImTextureData* tex = IM_NEW(ImTextureData)();
    // All formats are converted to RGBA8: ImGui 1.93 backends assert RGBA32 for user textures.
    tex->Create(ImTextureFormat_RGBA32, static_cast<int>(desc->width), static_cast<int>(desc->height));
    const uint32_t rgba_size = static_cast<uint32_t>(tex->GetSizeInBytes());
    const int converted =
        distimgui_texture_convert(desc->pixels, desc->width, desc->height, desc->format, tex->GetPixels(), rgba_size, DISTIMGUI_TEXTURE_RGBA32);
    if (converted != 0)
    {
        IM_DELETE(tex);
        return 2;
    }
    HostTextureMeta meta;
    meta.format = desc->format;
    meta.width = desc->width;
    meta.height = desc->height;
    g_texture_meta[tex] = meta;
    tex->SetStatus(ImTextureStatus_WantCreate);
    ImGui::RegisterUserTexture(tex);
    *out_id = static_cast<distimgui_texture_id>(reinterpret_cast<uintptr_t>(tex));
    return 0;
}

int32_t HostTextureUpdate(void* /*user*/, distimgui_texture_id texture, const void* pixels, uint32_t pixels_size)
{
    ImTextureData* tex = TextureFromId(texture);
    if (tex == nullptr || pixels == nullptr)
    {
        return 1;
    }
    const auto found = g_texture_meta.find(tex);
    if (found == g_texture_meta.end())
    {
        return 4;
    }
    const HostTextureMeta& meta = found->second;
    const uint64_t expected = static_cast<uint64_t>(meta.width) * meta.height * static_cast<uint64_t>(BytesPerPixel(meta.format));
    if (static_cast<uint64_t>(pixels_size) != expected)
    {
        return 2;
    }
    if (tex->Status == ImTextureStatus_Destroyed || tex->Status == ImTextureStatus_WantDestroy)
    {
        return 3;
    }
    const int converted = distimgui_texture_convert(
        pixels, meta.width, meta.height, meta.format, tex->GetPixels(), static_cast<uint32_t>(tex->GetSizeInBytes()), DISTIMGUI_TEXTURE_RGBA32);
    if (converted != 0)
    {
        return 4;
    }
    if (tex->Status != ImTextureStatus_WantCreate)
    {
        ImTextureDataQueueUpload(tex, 0, 0, tex->Width, tex->Height);
    }
    return 0;
}

void HostTextureDestroy(void* /*user*/, distimgui_texture_id texture)
{
    ImTextureData* tex = TextureFromId(texture);
    if (tex == nullptr)
    {
        return;
    }
    for (ImTextureData* pending : g_pending_destroy)
    {
        if (pending == tex)
        {
            return;
        }
    }
    tex->WantDestroyNextFrame = true;
    g_pending_destroy.push_back(tex);
}

void ReleasePendingTextures()
{
    if (g_pending_destroy.empty())
    {
        return;
    }
    for (size_t index = 0; index < g_pending_destroy.size();)
    {
        ImTextureData* tex = g_pending_destroy[index];
        if (tex->Status == ImTextureStatus_Destroyed)
        {
            if (ImGui::GetCurrentContext() != nullptr)
            {
                ImGui::UnregisterUserTexture(tex);
            }
            g_texture_meta.erase(tex);
            IM_DELETE(tex);
            g_pending_destroy.erase(g_pending_destroy.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }
        index++;
    }
}

/* ------------------------------------------------------------------ frame capture for renderer plugins */

struct FrameStorage
{
    std::vector<distimgui_draw_list> lists;
    std::vector<distimgui_draw_cmd> cmds;
    std::vector<distimgui_texture_update> textures;
};

FrameStorage g_frame;

void CaptureFrame(distimgui_draw_data* out)
{
    if (out == nullptr)
    {
        return;
    }
    const uint32_t requested = out->struct_size != 0 ? out->struct_size : sizeof(*out);
    g_frame.lists.clear();
    g_frame.cmds.clear();
    g_frame.textures.clear();

    ImDrawData* draw_data = ImGui::GetCurrentContext() != nullptr ? ImGui::GetDrawData() : nullptr;
    if (draw_data != nullptr)
    {
        uint32_t total_commands = 0;
        for (int list_index = 0; list_index < draw_data->CmdLists.Size; list_index++)
        {
            total_commands += static_cast<uint32_t>(draw_data->CmdLists[list_index]->CmdBuffer.Size);
        }
        g_frame.lists.reserve(static_cast<size_t>(draw_data->CmdLists.Size));
        g_frame.cmds.reserve(total_commands);

        for (int list_index = 0; list_index < draw_data->CmdLists.Size; list_index++)
        {
            const ImDrawList* list = draw_data->CmdLists[list_index];
            const size_t command_base = g_frame.cmds.size();
            for (int command_index = 0; command_index < list->CmdBuffer.Size; command_index++)
            {
                const ImDrawCmd& source = list->CmdBuffer[command_index];
                distimgui_draw_cmd command = {};
                command.elem_count = source.ElemCount;
                command.vtx_offset = source.VtxOffset;
                command.idx_offset = source.IdxOffset;
                command.clip_rect[0] = source.ClipRect.x;
                command.clip_rect[1] = source.ClipRect.y;
                command.clip_rect[2] = source.ClipRect.z;
                command.clip_rect[3] = source.ClipRect.w;
                command.texture_key = source.TexRef._TexData != nullptr ? static_cast<uint64_t>(reinterpret_cast<uintptr_t>(source.TexRef._TexData))
                                                                        : static_cast<uint64_t>(source.TexRef._TexID);
                command.has_callback = source.UserCallback != nullptr ? 1u : 0u;
                g_frame.cmds.push_back(command);
            }
            distimgui_draw_list entry = {};
            entry.verts = reinterpret_cast<const distimgui_draw_vert*>(list->VtxBuffer.Data);
            entry.vertex_count = static_cast<uint32_t>(list->VtxBuffer.Size);
            entry.indices = reinterpret_cast<const uint8_t*>(list->IdxBuffer.Data);
            entry.index_count = static_cast<uint32_t>(list->IdxBuffer.Size);
            entry.index_size = static_cast<uint32_t>(sizeof(ImDrawIdx));
            entry.cmds = g_frame.cmds.empty() ? nullptr : &g_frame.cmds[command_base];
            entry.cmd_count = static_cast<uint32_t>(list->CmdBuffer.Size);
            g_frame.lists.push_back(entry);
        }

        const ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
        for (int index = 0; index < platform_io.Textures.Size; index++)
        {
            ImTextureData* tex = platform_io.Textures[index];
            if (tex == nullptr || tex->Status == ImTextureStatus_OK)
            {
                continue;
            }
            distimgui_texture_update update = {};
            if (tex->Status == ImTextureStatus_WantCreate)
            {
                update.status = DISTIMGUI_TEXTURE_WANT_CREATE;
            }
            else if (tex->Status == ImTextureStatus_WantUpdates)
            {
                update.status = DISTIMGUI_TEXTURE_WANT_UPDATES;
            }
            else
            {
                update.status = DISTIMGUI_TEXTURE_WANT_DESTROY;
            }
            update.format = tex->Format == ImTextureFormat_Alpha8 ? DISTIMGUI_TEXTURE_ALPHA8 : DISTIMGUI_TEXTURE_RGBA32;
            update.width = static_cast<uint32_t>(tex->Width);
            update.height = static_cast<uint32_t>(tex->Height);
            update.key = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(tex));
            if (update.status != DISTIMGUI_TEXTURE_WANT_DESTROY)
            {
                update.pixels = tex->Pixels;
                update.pixels_size = static_cast<uint32_t>(tex->GetSizeInBytes());
            }
            g_frame.textures.push_back(update);
        }
    }

    distimgui_draw_data result = {};
    result.struct_size = sizeof(result);
    result.lists = g_frame.lists.empty() ? nullptr : g_frame.lists.data();
    result.list_count = static_cast<uint32_t>(g_frame.lists.size());
    result.textures = g_frame.textures.empty() ? nullptr : g_frame.textures.data();
    result.texture_count = static_cast<uint32_t>(g_frame.textures.size());
    if (draw_data != nullptr)
    {
        result.display_pos[0] = draw_data->DisplayPos.x;
        result.display_pos[1] = draw_data->DisplayPos.y;
        result.display_size[0] = draw_data->DisplaySize.x;
        result.display_size[1] = draw_data->DisplaySize.y;
        result.framebuffer_scale[0] = draw_data->FramebufferScale.x;
        result.framebuffer_scale[1] = draw_data->FramebufferScale.y;
    }
    std::memcpy(out, &result, requested < sizeof(result) ? requested : sizeof(result));
}

/* ------------------------------------------------------------------ input, for display plugins */

void HostIoAddMousePos(void* /*user*/, float x, float y)
{
    if (ImGui::GetCurrentContext() != nullptr)
    {
        ImGui::GetIO().AddMousePosEvent(x, y);
    }
}

void HostIoAddMouseButton(void* /*user*/, int32_t button, int32_t down)
{
    if (ImGui::GetCurrentContext() != nullptr && button >= 0 && button < 5)
    {
        ImGui::GetIO().AddMouseButtonEvent(button, down != 0);
    }
}

void HostIoAddMouseWheel(void* /*user*/, float wheel_x, float wheel_y)
{
    if (ImGui::GetCurrentContext() != nullptr)
    {
        ImGui::GetIO().AddMouseWheelEvent(wheel_x, wheel_y);
    }
}

void HostIoAddKey(void* /*user*/, int32_t key, int32_t down)
{
    if (ImGui::GetCurrentContext() != nullptr && key > 0)
    {
        ImGui::GetIO().AddKeyEvent(static_cast<ImGuiKey>(key), down != 0);
    }
}

int32_t HostKeyFromName(void* /*user*/, const char* name)
{
    if (name == nullptr)
    {
        return 0;
    }
    if (name[0] >= 'A' && name[0] <= 'Z' && name[1] == '\0')
    {
        return static_cast<int32_t>(ImGuiKey_A + (name[0] - 'A'));
    }
    if (name[0] >= '0' && name[0] <= '9' && name[1] == '\0')
    {
        return static_cast<int32_t>(ImGuiKey_0 + (name[0] - '0'));
    }
    struct Named
    {
        const char* name;
        ImGuiKey key;
    };
    static const Named kNamed[] = {
        {"Tab", ImGuiKey_Tab},
        {"LeftArrow", ImGuiKey_LeftArrow},
        {"RightArrow", ImGuiKey_RightArrow},
        {"UpArrow", ImGuiKey_UpArrow},
        {"DownArrow", ImGuiKey_DownArrow},
        {"PageUp", ImGuiKey_PageUp},
        {"PageDown", ImGuiKey_PageDown},
        {"Home", ImGuiKey_Home},
        {"End", ImGuiKey_End},
        {"Insert", ImGuiKey_Insert},
        {"Delete", ImGuiKey_Delete},
        {"Backspace", ImGuiKey_Backspace},
        {"Space", ImGuiKey_Space},
        {"Enter", ImGuiKey_Enter},
        {"Escape", ImGuiKey_Escape},
        {"LeftCtrl", ImGuiKey_LeftCtrl},
        {"LeftShift", ImGuiKey_LeftShift},
        {"LeftAlt", ImGuiKey_LeftAlt},
        {"RightCtrl", ImGuiKey_RightCtrl},
        {"RightShift", ImGuiKey_RightShift},
        {"RightAlt", ImGuiKey_RightAlt},
        {"Apostrophe", ImGuiKey_Apostrophe},
        {"Comma", ImGuiKey_Comma},
        {"Minus", ImGuiKey_Minus},
        {"Period", ImGuiKey_Period},
        {"Slash", ImGuiKey_Slash},
        {"Semicolon", ImGuiKey_Semicolon},
        {"Equal", ImGuiKey_Equal},
        {"LeftBracket", ImGuiKey_LeftBracket},
        {"Backslash", ImGuiKey_Backslash},
        {"RightBracket", ImGuiKey_RightBracket},
        {"GraveAccent", ImGuiKey_GraveAccent},
        {"CapsLock", ImGuiKey_CapsLock},
    };
    for (size_t i = 0; i < sizeof(kNamed) / sizeof(kNamed[0]); i++)
    {
        if (std::strcmp(name, kNamed[i].name) == 0)
        {
            return static_cast<int32_t>(kNamed[i].key);
        }
    }
    if (name[0] == 'F' && name[1] >= '1' && name[1] <= '9' && name[2] == '\0')
    {
        return static_cast<int32_t>(ImGuiKey_F1 + (name[1] - '1'));
    }
    if (name[0] == 'F' && name[1] == '1' && name[2] >= '0' && name[2] <= '2' && name[3] == '\0')
    {
        return static_cast<int32_t>(ImGuiKey_F1 + 9 + (name[2] - '0'));
    }
    return 0;
}

void HostIoAddInputChars(void* /*user*/, const char* utf8, uint32_t len)
{
    if (ImGui::GetCurrentContext() == nullptr || utf8 == nullptr || len == 0)
    {
        return;
    }
    std::string text(utf8, len);
    ImGui::GetIO().AddInputCharactersUTF8(text.c_str());
}

void HostIoSetDisplaySize(void* /*user*/, float width, float height)
{
    if (ImGui::GetCurrentContext() != nullptr && width > 0.0f && height > 0.0f)
    {
        ImGui::GetIO().DisplaySize = ImVec2(width, height);
    }
}

void HostTexturesProcessed(void* /*user*/)
{
    if (ImGui::GetCurrentContext() == nullptr)
    {
        return;
    }
    const ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    for (int i = 0; i < platform_io.Textures.Size; i++)
    {
        ImTextureData* tex = platform_io.Textures[i];
        if (tex == nullptr)
        {
            continue;
        }
        if (tex->Status == ImTextureStatus_WantCreate || tex->Status == ImTextureStatus_WantUpdates)
        {
            tex->SetStatus(ImTextureStatus_OK);
        }
        else if (tex->Status == ImTextureStatus_WantDestroy)
        {
            tex->SetTexID(ImTextureID_Invalid);
            tex->SetStatus(ImTextureStatus_Destroyed);
        }
    }
}

void HostInvalidateTextures()
{
    if (ImGui::GetCurrentContext() == nullptr)
    {
        return;
    }
    const ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    for (int i = 0; i < platform_io.Textures.Size; i++)
    {
        ImTextureData* tex = platform_io.Textures[i];
        if (tex == nullptr)
        {
            continue;
        }
        if (tex->Status == ImTextureStatus_OK || tex->Status == ImTextureStatus_WantUpdates)
        {
            tex->SetStatus(ImTextureStatus_WantCreate);
        }
    }
}

/* ------------------------------------------------------------------ services version 4 */

uint32_t AppendUtf8(char* out, uint32_t capacity, uint32_t at, uint32_t codepoint)
{
    char bytes[4];
    uint32_t length = 0;
    if (codepoint < 0x80u)
    {
        bytes[length++] = static_cast<char>(codepoint);
    }
    else if (codepoint < 0x800u)
    {
        bytes[length++] = static_cast<char>(0xC0u | (codepoint >> 6));
        bytes[length++] = static_cast<char>(0x80u | (codepoint & 0x3Fu));
    }
    else if (codepoint < 0x10000u)
    {
        bytes[length++] = static_cast<char>(0xE0u | (codepoint >> 12));
        bytes[length++] = static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[length++] = static_cast<char>(0x80u | (codepoint & 0x3Fu));
    }
    else
    {
        bytes[length++] = static_cast<char>(0xF0u | (codepoint >> 18));
        bytes[length++] = static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu));
        bytes[length++] = static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[length++] = static_cast<char>(0x80u | (codepoint & 0x3Fu));
    }
    for (uint32_t i = 0; i < length && at + 1u < capacity; i++)
    {
        out[at++] = bytes[i];
    }
    return at;
}

void HostIoGetState(void* /*user*/, distimgui_input_state* out)
{
    if (out == nullptr)
    {
        return;
    }
    std::memset(out, 0, sizeof(*out));
    out->struct_size = sizeof(*out);
    if (ImGui::GetCurrentContext() == nullptr)
    {
        return;
    }
    const ImGuiIO& io = ImGui::GetIO();
    out->focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) ? 1 : 0;
    out->config_macosx_behaviors = io.ConfigMacOSXBehaviors ? 1 : 0;
    out->display_size[0] = io.DisplaySize.x;
    out->display_size[1] = io.DisplaySize.y;
    out->framebuffer_scale[0] = io.DisplayFramebufferScale.x;
    out->framebuffer_scale[1] = io.DisplayFramebufferScale.y;
    out->delta_time = io.DeltaTime;
    out->time = static_cast<float>(ImGui::GetTime());
    out->has_mouse = ImGui::IsMousePosValid(&io.MousePos) ? 1 : 0;
    out->mouse_x = io.MousePos.x;
    out->mouse_y = io.MousePos.y;
    for (int button = 0; button < 3; button++)
    {
        out->mouse_down[button] = io.MouseDown[button] ? 1 : 0;
    }
    out->mouse_wheel = io.MouseWheel;
    out->mouse_wheel_h = io.MouseWheelH;
    const int named_count = ImGuiKey_NamedKey_END - ImGuiKey_NamedKey_BEGIN;
    for (uint32_t i = 0; i < DISTIMGUI_INPUT_KEY_COUNT && static_cast<int>(i) < named_count; i++)
    {
        const ImGuiKey key = static_cast<ImGuiKey>(ImGuiKey_NamedKey_BEGIN + static_cast<int>(i));
        if (key >= ImGuiKey_NamedKey_BEGIN && key < ImGuiKey_NamedKey_END)
        {
            out->key_down[i] = ImGui::IsKeyDown(key) ? 1 : 0;
        }
    }
    uint32_t at = 0;
    for (int i = 0; i < io.InputQueueCharacters.Size; i++)
    {
        at = AppendUtf8(out->text, sizeof(out->text), at, static_cast<uint32_t>(io.InputQueueCharacters[i]));
    }
    out->text_length = at;
    out->text[at] = '\0';
}

uint32_t HostIoGetClipboard(void* /*user*/, char* buffer, uint32_t capacity)
{
    const char* text = ImGui::GetCurrentContext() != nullptr ? ImGui::GetClipboardText() : nullptr;
    if (text == nullptr)
    {
        text = "";
    }
    const uint32_t length = static_cast<uint32_t>(std::strlen(text));
    if (buffer != nullptr && capacity > 0u)
    {
        const uint32_t copy = length < capacity - 1u ? length : capacity - 1u;
        std::memcpy(buffer, text, copy);
        buffer[copy] = '\0';
    }
    return length;
}

void HostIoSetClipboard(void* /*user*/, const char* text)
{
    if (ImGui::GetCurrentContext() != nullptr)
    {
        ImGui::SetClipboardText(text != nullptr ? text : "");
    }
}

int32_t HostDrawMesh(void* /*user*/,
                     const distimgui_mesh_vertex* verts,
                     uint32_t vertex_count,
                     const uint32_t* indices,
                     uint32_t index_count,
                     distimgui_texture_id texture,
                     const float clip_rect[4])
{
    ImDrawList* draw = DrawList();
    ImTextureData* tex = TextureFromId(texture);
    if (draw == nullptr || tex == nullptr || verts == nullptr || indices == nullptr || vertex_count == 0u || index_count == 0u)
    {
        return 1;
    }
    if ((index_count % 3u) != 0u)
    {
        return 2;
    }
    const uint32_t relative_base = static_cast<uint32_t>(draw->VtxBuffer.Size) - draw->_CmdHeader.VtxOffset;
    if (relative_base + vertex_count >= 65536u)
    {
        return 3; /* the host draw list is 16-bit indexed and has no room left for this mesh */
    }
    for (uint32_t i = 0; i < index_count; i++)
    {
        if (indices[i] >= vertex_count)
        {
            return 4;
        }
    }
    // Give whatever the host was drawing its own command, then append the mesh as one command.
    if (draw->CmdBuffer.Size == 0 || draw->CmdBuffer[draw->CmdBuffer.Size - 1].ElemCount != 0u)
    {
        draw->AddDrawCmd();
    }
    const uint32_t vtx_base = static_cast<uint32_t>(draw->VtxBuffer.Size);
    const uint32_t idx_base = static_cast<uint32_t>(draw->IdxBuffer.Size);
    for (uint32_t i = 0; i < vertex_count; i++)
    {
        ImDrawVert vertex;
        vertex.pos = ImVec2(verts[i].pos[0], verts[i].pos[1]);
        vertex.uv = ImVec2(verts[i].uv[0], verts[i].uv[1]);
        vertex.col = verts[i].color;
        draw->VtxBuffer.push_back(vertex);
    }
    for (uint32_t i = 0; i < index_count; i++)
    {
        draw->IdxBuffer.push_back(static_cast<ImDrawIdx>(relative_base + indices[i]));
    }
    draw->_VtxWritePtr = draw->VtxBuffer.Data + draw->VtxBuffer.Size;
    draw->_IdxWritePtr = draw->IdxBuffer.Data + draw->IdxBuffer.Size;

    ImDrawCmd cmd;
    cmd.ClipRect = draw->_CmdHeader.ClipRect;
    if (clip_rect != nullptr && clip_rect[0] <= clip_rect[2] && clip_rect[1] <= clip_rect[3])
    {
        cmd.ClipRect = ImVec4(clip_rect[0], clip_rect[1], clip_rect[2], clip_rect[3]);
    }
    cmd.TexRef = tex->GetTexRef();
    cmd.VtxOffset = draw->_CmdHeader.VtxOffset;
    cmd.IdxOffset = idx_base;
    cmd.ElemCount = index_count;
    cmd.UserCallback = nullptr;
    cmd.UserCallbackData = nullptr;
    draw->CmdBuffer.push_back(cmd);
    draw->AddDrawCmd();
    draw->_VtxCurrentIdx += vertex_count;
    (void)vtx_base;
    return 0;
}

void HostIoSetFramebufferScale(void* /*user*/, float scale_x, float scale_y)
{
    if (ImGui::GetCurrentContext() != nullptr && scale_x > 0.0f && scale_y > 0.0f)
    {
        ImGui::GetIO().DisplayFramebufferScale = ImVec2(scale_x, scale_y);
    }
}

/* ------------------------------------------------------------------ services version 6: module host */

void* HostPluginOpen(void* /*user*/, const char* path, const char** out_reason)
{
    if (out_reason != nullptr)
    {
        *out_reason = "";
    }
    if (path == nullptr)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "plugin path is null";
        }
        return nullptr;
    }
    distimgui_plugin_handle* plugin = distimgui_loader_plugin_open(path);
    if (plugin == nullptr)
    {
        if (out_reason != nullptr)
        {
            *out_reason = distimgui_loader_error();
        }
        return nullptr;
    }
    const char* reason = nullptr;
    const int32_t code = distimgui_loader_plugin_init(plugin, distimgui_host_services_instance(), &reason);
    if (code != DISTIMGUI_PLUGIN_OK)
    {
        distimgui_loader_plugin_close(plugin);
        if (out_reason != nullptr)
        {
            *out_reason = reason != nullptr && reason[0] != '\0' ? reason : "plugin init failed";
        }
        return nullptr;
    }
    return plugin;
}

void HostPluginClose(void* /*user*/, void* plugin)
{
    if (plugin != nullptr)
    {
        distimgui_plugin_handle* handle = static_cast<distimgui_plugin_handle*>(plugin);
        distimgui_loader_plugin_shutdown(handle);
        distimgui_loader_plugin_close(handle);
    }
}

const char* HostPluginModuleId(void* /*user*/, void* plugin)
{
    if (plugin == nullptr)
    {
        return "";
    }
    const distimgui_plugin_info* info = distimgui_loader_plugin_info(static_cast<distimgui_plugin_handle*>(plugin));
    return info != nullptr && info->module_id != nullptr ? info->module_id : "";
}

const char* HostPluginManifest(void* /*user*/, void* plugin)
{
    if (plugin == nullptr)
    {
        return "";
    }
    const char* manifest = distimgui_loader_plugin_manifest(static_cast<distimgui_plugin_handle*>(plugin));
    return manifest != nullptr ? manifest : "";
}

int32_t HostPluginCall(void* /*user*/, void* plugin, const char* module, const char* function, distimgui_arg* args, uint32_t count, int* result)
{
    if (plugin == nullptr)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }
    if (module == nullptr || module[0] == '\0')
    {
        const distimgui_plugin_info* info = distimgui_loader_plugin_info(static_cast<distimgui_plugin_handle*>(plugin));
        module = info != nullptr ? info->module_id : nullptr;
    }
    if (module == nullptr || function == nullptr)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }
    return distimgui_tunnel_dispatch(module, function, args, count, result);
}

int32_t HostPluginDescribe(void* /*user*/, void* plugin, const char* module, const char* function, distimgui_signature* out)
{
    if (plugin == nullptr || out == nullptr)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }
    if (module == nullptr || module[0] == '\0')
    {
        const distimgui_plugin_info* info = distimgui_loader_plugin_info(static_cast<distimgui_plugin_handle*>(plugin));
        module = info != nullptr ? info->module_id : nullptr;
    }
    if (module == nullptr || function == nullptr)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }
    return distimgui_tunnel_describe(module, function, out);
}

/* ------------------------------------------------------------------ services version 7 */

int32_t HostImguiBindContext(void* /*user*/, void* context)
{
    ImGuiContext* current = ImGui::GetCurrentContext();
    if (context == nullptr || current == nullptr || context != static_cast<void*>(current))
    {
        return 1;
    }
    return 0;
}

distimgui_host_services g_services = {
    sizeof(distimgui_host_services),
    DISTIMGUI_HOST_SERVICES_VERSION,
    nullptr, /* user */
    &HostAlloc,
    &HostFree,
    &HostLog,
    &HostTunnelRegister,
    &HostGetRenderCaps,
    &HostInvisibleButton,
    &HostIsItemHovered,
    &HostIsItemActive,
    &HostGetCursorScreenPos,
    &HostGetContentRegionAvail,
    &HostCalcTextSize,
    &HostGetFrameHeight,
    &HostColorU32,
    &HostDummy,
    &HostDrawRectFilled,
    &HostDrawRectFilledMultiColor,
    &HostDrawRect,
    &HostDrawLine,
    &HostDrawCircleFilled,
    &HostDrawText,
    &HostDrawPathArcTo,
    &HostDrawPathStroke,
    &HostPushClipRect,
    &HostPopClipRect,
    &HostTextureCreate,
    &HostTextureUpdate,
    &HostTextureDestroy,
    &HostDrawImage,
    &HostIoAddMousePos,
    &HostIoAddMouseButton,
    &HostIoAddMouseWheel,
    &HostIoAddKey,
    &HostKeyFromName,
    &HostIoAddInputChars,
    &HostIoSetDisplaySize,
    &HostTexturesProcessed,
    &HostIoSetFramebufferScale,
    &HostIoGetState,
    &HostIoGetClipboard,
    &HostIoSetClipboard,
    &HostDrawMesh,
    distimgui_host_ui_tunnel(),
    &HostPluginOpen,
    &HostPluginClose,
    &HostPluginModuleId,
    &HostPluginManifest,
    &HostPluginCall,
    &HostPluginDescribe,
    nullptr, /* imgui_context, updated in distimgui_host_services_instance() */
    nullptr, /* imgui_function_table, updated in distimgui_host_services_instance() */
    nullptr, /* imgui_abi, updated in distimgui_host_services_instance() */
    &HostImguiBindContext,
};
}  // namespace

extern "C" const distimgui_host_services* distimgui_host_services_instance(void)
{
    EnsureInit();
    // The ImGui context is created by the application after process start and may be recreated
    // after a trusted plugin boundary error, so these three fields are sampled on every call.
    g_services.imgui_context = static_cast<void*>(ImGui::GetCurrentContext());
    g_services.imgui_function_table = distimgui_host_imgui_function_table();
    g_services.imgui_abi = distimgui_imgui_abi_descriptor();
    return &g_services;
}

extern "C" void distimgui_host_services_set_render_caps(const distimgui_render_caps* caps)
{
    EnsureInit();
    if (caps == nullptr)
    {
        return;
    }
    g_caps = *caps;
    g_caps.backend[sizeof(g_caps.backend) - 1] = '\0';
    if (g_caps.struct_size == 0)
    {
        g_caps.struct_size = sizeof(g_caps);
    }
}

extern "C" void distimgui_host_services_poll(void)
{
    ReleasePendingTextures();
}

extern "C" void distimgui_host_services_invalidate_textures(void)
{
    HostInvalidateTextures();
}

extern "C" int distimgui_host_services_capture_frame(distimgui_draw_data* out)
{
    if (out == nullptr)
    {
        return 1;
    }
    CaptureFrame(out);
    return 0;
}

extern "C" void distimgui_host_services_reset(void)
{
    ReleasePendingTextures();
    for (ImTextureData* tex : g_pending_destroy)
    {
        if (ImGui::GetCurrentContext() != nullptr)
        {
            ImGui::UnregisterUserTexture(tex);
        }
        g_texture_meta.erase(tex);
        IM_DELETE(tex);
    }
    g_pending_destroy.clear();
    g_texture_meta.clear();
    ResetCaps();
}
