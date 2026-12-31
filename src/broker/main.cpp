// Plugin broker process (ADR 0018, doc/16 section 9, stage E-1): loads an isolated plugin, serves
// its host-service calls through the shared-memory protocol and forwards widget calls by name.
// It links no Dear ImGui: everything that needs ImGui state is an INTERACT round trip to the host.

#include "host/distimgui_broker_protocol.h"
#include "host/distimgui_host.h"
#include "host/distimgui_plugin.h"
#include "host/distimgui_ui_tunnel.h"
#include "loader/distimgui_loader.h"
#include "tunnel/distimgui_tunnel.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace
{
distimgui_broker_shm* g_shm = nullptr;
HANDLE g_req = nullptr;
HANDLE g_rep = nullptr;
distimgui_render_caps g_caps = {};
distimgui_broker_command g_commands[DISTIMGUI_BROKER_MAX_COMMANDS];
uint32_t g_command_count = 0;
bool g_shutting_down = false;
uint8_t* g_frame = nullptr;
distimgui_broker_inputs g_inputs = {};
distimgui_display_plugin_handle* g_display = nullptr;
distimgui_plugin_handle* g_widget = nullptr;
bool g_display_ready = false;

uint32_t Align8(uint32_t value)
{
    return (value + 7u) & ~7u;
}

// Sends an INTERACT request; a payload larger than the inline data[1024] field is copied into the
// shared block right after the request struct (aligned to 8 bytes).
void InteractWithData(const distimgui_broker_interact& request, const void* data, uint32_t data_size, distimgui_broker_interact_reply* reply)
{
    if (reply != nullptr)
    {
        std::memset(reply, 0, sizeof(*reply));
    }
    if (g_shutting_down)
    {
        return;
    }
    uint8_t* raw = g_shm->payload.raw;
    const uint32_t offset = Align8(static_cast<uint32_t>(sizeof(distimgui_broker_interact)));
    if (data_size != 0u && (data == nullptr || offset + data_size > static_cast<uint32_t>(sizeof(g_shm->payload.raw))))
    {
        if (reply != nullptr)
        {
            reply->i[0] = 1;
        }
        return;
    }
    g_shm->header.type = DISTIMGUI_BROKER_MSG_INTERACT;
    g_shm->header.size = data_size;
    std::memcpy(raw, &request, sizeof(request));
    if (data_size != 0u)
    {
        std::memcpy(raw + offset, data, data_size);
    }
    SetEvent(g_rep);
    WaitForSingleObject(g_req, 10000);
    if (reply != nullptr)
    {
        std::memcpy(reply, &g_shm->payload.reply, sizeof(*reply));
    }
}

void Interact(const distimgui_broker_interact& request, distimgui_broker_interact_reply* reply)
{
    if (request.data_size > sizeof(request.data))
    {
        // Large payloads must go through InteractWithData with the bytes.
        if (reply != nullptr)
        {
            std::memset(reply, 0, sizeof(*reply));
            reply->i[0] = 1;
        }
        return;
    }
    if (g_shutting_down)
    {
        if (reply != nullptr)
        {
            std::memset(reply, 0, sizeof(*reply));
        }
        return;
    }
    g_shm->header.type = DISTIMGUI_BROKER_MSG_INTERACT;
    g_shm->header.size = sizeof(request);
    std::memcpy(&g_shm->payload.interact, &request, sizeof(request));
    SetEvent(g_rep);
    WaitForSingleObject(g_req, 10000);
    if (reply != nullptr)
    {
        std::memcpy(reply, &g_shm->payload.reply, sizeof(*reply));
    }
}

distimgui_broker_interact MakeInteract(uint32_t op)
{
    distimgui_broker_interact request;
    std::memset(&request, 0, sizeof(request));
    request.op = op;
    return request;
}

/* ------------------------------------------------------------------ shim: host services on the wire */

void* ShimAlloc(void* /*user*/, uint32_t size, uint32_t /*alignment*/)
{
    return size != 0 ? std::malloc(size) : nullptr;
}

void ShimFree(void* /*user*/, void* ptr)
{
    std::free(ptr);
}

void ShimLog(void* /*user*/, int32_t /*level*/, const char* text, uint32_t len)
{
    std::fprintf(stderr, "[broker] %.*s\n", static_cast<int>(len), text != nullptr ? text : "");
}

int32_t ShimTunnelRegister(void* /*user*/, const char* module, const distimgui_tunnel_entry* entries, uint32_t count)
{
    if (module == nullptr || entries == nullptr || count == 0)
    {
        return 1;
    }
    distimgui_tunnel_register_module(module, entries, count);
    distimgui_tunnel_install();
    return 0;
}

void ShimGetRenderCaps(void* /*user*/, distimgui_render_caps* out_caps)
{
    if (out_caps != nullptr)
    {
        *out_caps = g_caps;
    }
}

int32_t ShimInvisibleButton(void* /*user*/, const char* id, float width, float height, int32_t* hovered, int32_t* held, int32_t* clicked)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_INVISIBLE_BUTTON);
    request.f[0] = width;
    request.f[1] = height;
    if (id != nullptr)
    {
        std::strncpy(request.text, id, sizeof(request.text) - 1);
    }
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    if (hovered != nullptr)
    {
        *hovered = reply.i[1];
    }
    if (held != nullptr)
    {
        *held = reply.i[2];
    }
    if (clicked != nullptr)
    {
        *clicked = reply.i[0];
    }
    return reply.i[0];
}

int32_t ShimIsItemHovered(void* /*user*/)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_IS_ITEM_HOVERED);
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    return reply.i[0];
}

int32_t ShimIsItemActive(void* /*user*/)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_IS_ITEM_ACTIVE);
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    return reply.i[0];
}

void ShimGetCursorScreenPos(void* /*user*/, float* x, float* y)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_CURSOR_POS);
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    if (x != nullptr)
    {
        *x = reply.f[0];
    }
    if (y != nullptr)
    {
        *y = reply.f[1];
    }
}

void ShimGetContentRegionAvail(void* /*user*/, float* width, float* height)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_CONTENT_AVAIL);
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    if (width != nullptr)
    {
        *width = reply.f[0];
    }
    if (height != nullptr)
    {
        *height = reply.f[1];
    }
}

void ShimCalcTextSize(void* /*user*/, const char* text, uint32_t len, float* width, float* height)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_CALC_TEXT_SIZE);
    request.i[0] = static_cast<int32_t>(len);
    if (text != nullptr)
    {
        std::strncpy(request.text, text, sizeof(request.text) - 1);
    }
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    if (width != nullptr)
    {
        *width = reply.f[0];
    }
    if (height != nullptr)
    {
        *height = reply.f[1];
    }
}

float ShimGetFrameHeight(void* /*user*/)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_GET_FRAME_HEIGHT);
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    return reply.f[0];
}

uint32_t ShimColorU32(void* /*user*/, const float rgba[4])
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_COLOR_U32);
    for (int i = 0; i < 4 && rgba != nullptr; i++)
    {
        request.f[i] = rgba[i];
    }
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    return static_cast<uint32_t>(reply.u);
}

void ShimDummy(void* /*user*/, float width, float height)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_DUMMY);
    request.f[0] = width;
    request.f[1] = height;
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
}

int32_t ShimTextureCreate(void* /*user*/, const distimgui_texture_desc* desc, distimgui_texture_id* out_id)
{
    if (desc == nullptr || out_id == nullptr || (desc->pixels_size != 0 && desc->pixels == nullptr))
    {
        return 1;
    }
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_TEXTURE_CREATE);
    request.i[0] = static_cast<int32_t>(desc->format);
    request.i[1] = static_cast<int32_t>(desc->width);
    request.i[2] = static_cast<int32_t>(desc->height);
    request.data_size = desc->pixels_size;
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    if (desc->pixels_size <= sizeof(request.data))
    {
        if (desc->pixels != nullptr && desc->pixels_size != 0)
        {
            std::memcpy(request.data, desc->pixels, desc->pixels_size);
        }
        Interact(request, &reply);
    }
    else
    {
        InteractWithData(request, desc->pixels, desc->pixels_size, &reply);
    }
    *out_id = reply.u;
    return reply.i[0];
}

int32_t ShimTextureUpdate(void* /*user*/, distimgui_texture_id texture, const void* pixels, uint32_t pixels_size)
{
    if (pixels_size != 0 && pixels == nullptr)
    {
        return 1;
    }
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_TEXTURE_UPDATE);
    request.u = texture;
    request.i[0] = static_cast<int32_t>(pixels_size);
    request.data_size = pixels_size;
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    if (pixels_size <= sizeof(request.data))
    {
        if (pixels != nullptr && pixels_size != 0)
        {
            std::memcpy(request.data, pixels, pixels_size);
        }
        Interact(request, &reply);
    }
    else
    {
        InteractWithData(request, pixels, pixels_size, &reply);
    }
    return reply.i[0];
}

void ShimTextureDestroy(void* /*user*/, distimgui_texture_id texture)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_TEXTURE_DESTROY);
    request.u = texture;
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
}

distimgui_broker_command* AddCommand(uint32_t op)
{
    if (g_command_count >= DISTIMGUI_BROKER_MAX_COMMANDS)
    {
        return nullptr;
    }
    distimgui_broker_command& command = g_commands[g_command_count++];
    std::memset(&command, 0, sizeof(command));
    command.op = op;
    return &command;
}

void ShimDrawRectFilled(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float rounding)
{
    if (distimgui_broker_command* c = AddCommand(DISTIMGUI_BROKER_CMD_RECT_FILLED))
    {
        c->f[0] = x0;
        c->f[1] = y0;
        c->f[2] = x1;
        c->f[3] = y1;
        c->f[4] = rounding;
        c->col = col;
    }
}

void ShimDrawRectFilledMultiColor(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t tl, uint32_t tr, uint32_t br, uint32_t bl)
{
    if (distimgui_broker_command* c = AddCommand(DISTIMGUI_BROKER_CMD_RECT_FILLED_MULTI))
    {
        c->f[0] = x0;
        c->f[1] = y0;
        c->f[2] = x1;
        c->f[3] = y1;
        c->col2[0] = tl;
        c->col2[1] = tr;
        c->col2[2] = br;
        c->col2[3] = bl;
    }
}

void ShimDrawRect(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float rounding, float thickness)
{
    if (distimgui_broker_command* c = AddCommand(DISTIMGUI_BROKER_CMD_RECT))
    {
        c->f[0] = x0;
        c->f[1] = y0;
        c->f[2] = x1;
        c->f[3] = y1;
        c->f[4] = rounding;
        c->f[5] = thickness;
        c->col = col;
    }
}

void ShimDrawLine(void* /*user*/, float x0, float y0, float x1, float y1, uint32_t col, float thickness)
{
    if (distimgui_broker_command* c = AddCommand(DISTIMGUI_BROKER_CMD_LINE))
    {
        c->f[0] = x0;
        c->f[1] = y0;
        c->f[2] = x1;
        c->f[3] = y1;
        c->f[4] = thickness;
        c->col = col;
    }
}

void ShimDrawCircleFilled(void* /*user*/, float cx, float cy, float radius, uint32_t col, int32_t segments)
{
    if (distimgui_broker_command* c = AddCommand(DISTIMGUI_BROKER_CMD_CIRCLE_FILLED))
    {
        c->f[0] = cx;
        c->f[1] = cy;
        c->f[2] = radius;
        c->f[3] = static_cast<float>(segments);
        c->col = col;
    }
}

void ShimDrawText(void* /*user*/, float x, float y, uint32_t col, const char* text, uint32_t len)
{
    if (distimgui_broker_command* c = AddCommand(DISTIMGUI_BROKER_CMD_TEXT))
    {
        c->f[0] = x;
        c->f[1] = y;
        c->col = col;
        const uint32_t copy = len < sizeof(c->text) - 1 ? len : static_cast<uint32_t>(sizeof(c->text) - 1);
        if (text != nullptr && copy != 0)
        {
            std::memcpy(c->text, text, copy);
        }
        c->text_len = copy;
    }
}

void ShimDrawPathArcTo(void* /*user*/, float cx, float cy, float radius, float a_min, float a_max, int32_t segments)
{
    if (distimgui_broker_command* c = AddCommand(DISTIMGUI_BROKER_CMD_PATH_ARC_TO))
    {
        c->f[0] = cx;
        c->f[1] = cy;
        c->f[2] = radius;
        c->f[3] = a_min;
        c->f[4] = a_max;
        c->f[5] = static_cast<float>(segments);
    }
}

void ShimDrawPathStroke(void* /*user*/, uint32_t col, int32_t flags, float thickness)
{
    if (distimgui_broker_command* c = AddCommand(DISTIMGUI_BROKER_CMD_PATH_STROKE))
    {
        c->col = col;
        c->f[0] = static_cast<float>(flags);
        c->f[1] = thickness;
    }
}

void ShimPushClipRect(void* /*user*/, float x0, float y0, float x1, float y1, int32_t intersect_with_current)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_PUSH_CLIP_RECT);
    request.f[0] = x0;
    request.f[1] = y0;
    request.f[2] = x1;
    request.f[3] = y1;
    request.i[0] = intersect_with_current;
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
}

void ShimPopClipRect(void* /*user*/)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_POP_CLIP_RECT);
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
}

void ShimDrawImage(
    void* /*user*/, distimgui_texture_id texture, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, uint32_t tint_col)
{
    if (distimgui_broker_command* c = AddCommand(DISTIMGUI_BROKER_CMD_IMAGE))
    {
        c->texture = texture;
        c->f[0] = x0;
        c->f[1] = y0;
        c->f[2] = x1;
        c->f[3] = y1;
        c->f[4] = u0;
        c->f[5] = v0;
        c->f[6] = u1;
        c->f[7] = v1;
        c->col = tint_col;
    }
}

void ShimIoAddMousePos(void* /*user*/, float x, float y)
{
    g_inputs.mouse_x = x;
    g_inputs.mouse_y = y;
    g_inputs.has_mouse = 1;
}

void ShimIoAddMouseButton(void* /*user*/, int32_t button, int32_t down)
{
    if (button >= 0 && button < 3)
    {
        g_inputs.mouse_buttons[button] = down;
    }
}

void ShimIoAddMouseWheel(void* /*user*/, float wheel_x, float wheel_y)
{
    g_inputs.wheel_x = wheel_x;
    g_inputs.wheel_y = wheel_y;
}

void ShimIoAddKey(void* /*user*/, int32_t key, int32_t down)
{
    if (g_inputs.key_count < DISTIMGUI_BROKER_MAX_KEYS)
    {
        g_inputs.keys[g_inputs.key_count].key = key;
        g_inputs.keys[g_inputs.key_count].down = down;
        g_inputs.key_count++;
    }
}

int32_t ShimKeyFromName(void* /*user*/, const char* name)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_KEY_FROM_NAME);
    if (name != nullptr)
    {
        std::strncpy(request.text, name, sizeof(request.text) - 1);
    }
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    return reply.i[0];
}

void ShimIoAddInputChars(void* /*user*/, const char* utf8, uint32_t len)
{
    if (utf8 == nullptr)
    {
        return;
    }
    for (uint32_t i = 0; i < len && g_inputs.char_count < DISTIMGUI_BROKER_MAX_CHARS; i++)
    {
        g_inputs.chars[g_inputs.char_count++] = utf8[i];
    }
}

void ShimIoSetDisplaySize(void* /*user*/, float width, float height)
{
    g_inputs.display_size[0] = width;
    g_inputs.display_size[1] = height;
}

void ShimIoSetFramebufferScale(void* /*user*/, float scale_x, float scale_y)
{
    g_inputs.framebuffer_scale[0] = scale_x;
    g_inputs.framebuffer_scale[1] = scale_y;
}

void ShimTexturesProcessed(void* /*user*/) {}

uint32_t ShimIoGetClipboard(void* /*user*/, char* buffer, uint32_t capacity)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_GET_CLIPBOARD);
    request.i[0] = static_cast<int32_t>(capacity < sizeof(request.text) ? capacity : sizeof(request.text));
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    if (buffer != nullptr && capacity > 0u && reply.i[0] > 0)
    {
        const uint32_t copy = static_cast<uint32_t>(reply.i[0]) < capacity - 1u ? static_cast<uint32_t>(reply.i[0]) : capacity - 1u;
        std::memcpy(buffer, reply.text, copy);
        buffer[copy] = '\0';
    }
    return static_cast<uint32_t>(reply.i[0] > 0 ? reply.i[0] : 0);
}

void ShimIoSetClipboard(void* /*user*/, const char* text)
{
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_SET_CLIPBOARD);
    if (text != nullptr)
    {
        std::strncpy(request.text, text, sizeof(request.text) - 1);
    }
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
}

extern "C" const distimgui_ui_tunnel* distimgui_broker_ui_tunnel(void);

const distimgui_host_services g_services = {
    sizeof(distimgui_host_services),
    DISTIMGUI_HOST_SERVICES_VERSION,
    nullptr,
    &ShimAlloc,
    &ShimFree,
    &ShimLog,
    &ShimTunnelRegister,
    &ShimGetRenderCaps,
    &ShimInvisibleButton,
    &ShimIsItemHovered,
    &ShimIsItemActive,
    &ShimGetCursorScreenPos,
    &ShimGetContentRegionAvail,
    &ShimCalcTextSize,
    &ShimGetFrameHeight,
    &ShimColorU32,
    &ShimDummy,
    &ShimDrawRectFilled,
    &ShimDrawRectFilledMultiColor,
    &ShimDrawRect,
    &ShimDrawLine,
    &ShimDrawCircleFilled,
    &ShimDrawText,
    &ShimDrawPathArcTo,
    &ShimDrawPathStroke,
    &ShimPushClipRect,
    &ShimPopClipRect,
    &ShimTextureCreate,
    &ShimTextureUpdate,
    &ShimTextureDestroy,
    &ShimDrawImage,
    &ShimIoAddMousePos,
    &ShimIoAddMouseButton,
    &ShimIoAddMouseWheel,
    &ShimIoAddKey,
    &ShimKeyFromName,
    &ShimIoAddInputChars,
    &ShimIoSetDisplaySize,
    &ShimTexturesProcessed,
    &ShimIoSetFramebufferScale,
    nullptr, /* io_get_state: widgets over IPC gain services v4 in a later stage */
    &ShimIoGetClipboard,
    &ShimIoSetClipboard,
    nullptr,
    distimgui_broker_ui_tunnel(),
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr, /* imgui_context */
    nullptr, /* imgui_function_table */
    nullptr, /* imgui_abi */
    nullptr, /* imgui_bind_context */
};

/* Rebuild the C frame mirror from the serialized frame block and present it. */
void PresentFrame()
{
    if (g_display == nullptr || g_frame == nullptr)
    {
        return;
    }
    const distimgui_broker_frame_header* header = reinterpret_cast<const distimgui_broker_frame_header*>(g_frame);
    if (header->magic != DISTIMGUI_BROKER_FRAME_MAGIC || header->total_size > DISTIMGUI_BROKER_FRAME_BLOCK_SIZE)
    {
        return;
    }
    static std::vector<distimgui_draw_list> lists;
    static std::vector<distimgui_texture_update> textures;
    lists.resize(header->list_count);
    textures.resize(header->texture_count);
    const distimgui_broker_frame_list* frame_lists = reinterpret_cast<const distimgui_broker_frame_list*>(g_frame + header->list_offset);
    for (uint32_t i = 0; i < header->list_count; i++)
    {
        distimgui_draw_list& list = lists[i];
        std::memset(&list, 0, sizeof(list));
        list.verts = reinterpret_cast<const distimgui_draw_vert*>(g_frame + frame_lists[i].vertex_offset);
        list.vertex_count = frame_lists[i].vertex_count;
        list.indices = g_frame + frame_lists[i].index_offset;
        list.index_count = frame_lists[i].index_count;
        list.index_size = frame_lists[i].index_size;
        list.cmds = reinterpret_cast<const distimgui_draw_cmd*>(g_frame + frame_lists[i].cmd_offset);
        list.cmd_count = frame_lists[i].cmd_count;
    }
    const distimgui_broker_frame_texture* frame_textures = reinterpret_cast<const distimgui_broker_frame_texture*>(g_frame + header->texture_offset);
    for (uint32_t i = 0; i < header->texture_count; i++)
    {
        distimgui_texture_update& update = textures[i];
        update.status = frame_textures[i].status;
        update.format = frame_textures[i].format;
        update.width = frame_textures[i].width;
        update.height = frame_textures[i].height;
        update.pixels = frame_textures[i].pixels_offset != 0 ? g_frame + frame_textures[i].pixels_offset : nullptr;
        update.pixels_size = frame_textures[i].pixels_size;
        update.key = frame_textures[i].key;
        update.reserved = 0;
    }
    distimgui_draw_data mirror;
    std::memset(&mirror, 0, sizeof(mirror));
    mirror.struct_size = sizeof(mirror);
    mirror.lists = lists.empty() ? nullptr : lists.data();
    mirror.list_count = header->list_count;
    mirror.textures = textures.empty() ? nullptr : textures.data();
    mirror.texture_count = header->texture_count;
    mirror.display_pos[0] = header->display_pos[0];
    mirror.display_pos[1] = header->display_pos[1];
    mirror.display_size[0] = header->display_size[0];
    mirror.display_size[1] = header->display_size[1];
    mirror.framebuffer_scale[0] = header->framebuffer_scale[0];
    mirror.framebuffer_scale[1] = header->framebuffer_scale[1];
    distimgui_loader_display_plugin_present(g_display, &mirror);
}

/* ------------------------------------------------------------------ argument conversion */

bool ConvertArgs(const distimgui_broker_call_request& call, distimgui_arg* args, void** storage)
{
    for (uint32_t i = 0; i < call.arg_count; i++)
    {
        const distimgui_broker_arg& source = call.args[i];
        args[i].kind = source.kind;
        args[i].count = source.count;
        args[i].capacity = 0;
        args[i].reserved = 0;
        args[i].value = nullptr;
        switch (source.kind)
        {
            case DISTIMGUI_ARG_INT:
            case DISTIMGUI_ARG_BOOL:
            {
                int32_t* value = new int32_t(static_cast<int32_t>(source.u.i));
                storage[i] = value;
                args[i].value = value;
                break;
            }
            case DISTIMGUI_ARG_FLOAT:
            {
                float* value = new float(static_cast<float>(source.u.d));
                storage[i] = value;
                args[i].value = value;
                break;
            }
            case DISTIMGUI_ARG_DOUBLE:
            {
                double* value = new double(source.u.d);
                storage[i] = value;
                args[i].value = value;
                break;
            }
            case DISTIMGUI_ARG_STR:
            {
                char* value = new char[sizeof(source.u.s) + 1];
                std::memcpy(value, source.u.s, sizeof(source.u.s));
                value[sizeof(source.u.s)] = '\0';
                storage[i] = value;
                args[i].value = value;
                break;
            }
            case DISTIMGUI_ARG_VEC2:
            case DISTIMGUI_ARG_VEC4:
            case DISTIMGUI_ARG_FLOATS:
            {
                float* value = new float[4];
                for (int k = 0; k < 4; k++)
                {
                    value[k] = source.u.v[k];
                }
                storage[i] = value;
                args[i].value = value;
                break;
            }
            case DISTIMGUI_ARG_PTR:
            {
                args[i].value = reinterpret_cast<void*>(static_cast<uintptr_t>(source.u.i));
                break;
            }
            default:
                break;
        }
    }
    return true;
}

void ReleaseArgs(const distimgui_arg* args, uint32_t count, void** storage)
{
    for (uint32_t i = 0; i < count; i++)
    {
        if (storage[i] == nullptr)
        {
            continue;
        }
        switch (args[i].kind)
        {
            case DISTIMGUI_ARG_INT:
            case DISTIMGUI_ARG_BOOL:
                delete static_cast<int32_t*>(storage[i]);
                break;
            case DISTIMGUI_ARG_FLOAT:
                delete static_cast<float*>(storage[i]);
                break;
            case DISTIMGUI_ARG_DOUBLE:
                delete static_cast<double*>(storage[i]);
                break;
            case DISTIMGUI_ARG_STR:
            case DISTIMGUI_ARG_VEC2:
            case DISTIMGUI_ARG_VEC4:
            case DISTIMGUI_ARG_FLOATS:
                delete[] static_cast<char*>(storage[i]);
                break;
            default:
                break;
        }
        storage[i] = nullptr;
    }
}

/* Copies scalar and vector arguments back after the call (strings are copied by value and not returned). */
void CollectBackArgs(const distimgui_arg* args, uint32_t count, distimgui_broker_arg* out)
{
    for (uint32_t i = 0; i < count; i++)
    {
        distimgui_broker_arg& target = out[i];
        std::memset(&target, 0, sizeof(target));
        target.kind = args[i].kind;
        target.count = args[i].count;
        if (args[i].value == nullptr)
        {
            continue;
        }
        switch (args[i].kind)
        {
            case DISTIMGUI_ARG_INT:
            case DISTIMGUI_ARG_BOOL:
                target.u.i = *static_cast<const int32_t*>(args[i].value);
                break;
            case DISTIMGUI_ARG_FLOAT:
                target.u.d = static_cast<double>(*static_cast<const float*>(args[i].value));
                break;
            case DISTIMGUI_ARG_DOUBLE:
                target.u.d = *static_cast<const double*>(args[i].value);
                break;
            case DISTIMGUI_ARG_VEC2:
            case DISTIMGUI_ARG_VEC4:
            case DISTIMGUI_ARG_FLOATS:
            {
                const float* source = static_cast<const float*>(args[i].value);
                const uint32_t values = args[i].kind == DISTIMGUI_ARG_VEC2 ? 2u
                                      : args[i].kind == DISTIMGUI_ARG_VEC4 ? 4u
                                                                           : (args[i].count < 4u ? args[i].count : 4u);
                for (uint32_t k = 0; k < values; k++)
                {
                    target.u.v[k] = source[k];
                }
                break;
            }
            default:
                break;
        }
    }
}
}  // namespace

extern "C" int32_t distimgui_broker_ui_call(const distimgui_broker_ui_request* request,
                                            const void* data,
                                            uint32_t data_size,
                                            distimgui_broker_ui_reply* reply,
                                            void* out_data,
                                            uint32_t out_capacity)
{
    if (g_shm == nullptr || g_req == nullptr || g_rep == nullptr || request == nullptr || reply == nullptr)
    {
        return 0;
    }
    uint8_t* raw = g_shm->payload.raw;
    const uint32_t request_offset = (static_cast<uint32_t>(sizeof(distimgui_broker_ui_request)) + 7u) & ~7u;
    const uint32_t raw_size = static_cast<uint32_t>(sizeof(g_shm->payload.raw));
    if (request_offset + data_size > raw_size)
    {
        return 0;
    }
    std::memset(raw, 0, sizeof(distimgui_broker_ui_request) + data_size);
    std::memcpy(raw, request, sizeof(*request));
    if (data != nullptr && data_size != 0u)
    {
        std::memcpy(raw + request_offset, data, data_size);
    }
    g_shm->header.type = DISTIMGUI_BROKER_MSG_UI_CALL;
    g_shm->header.seq++;
    g_shm->header.size = data_size;
    SetEvent(g_rep);
    if (WaitForSingleObject(g_req, 15000) != WAIT_OBJECT_0)
    {
        return 0;
    }
    std::memcpy(reply, raw, sizeof(*reply));
    const uint32_t reply_offset = (static_cast<uint32_t>(sizeof(distimgui_broker_ui_reply)) + 7u) & ~7u;
    if (out_data != nullptr && reply->data_size != 0u && out_capacity != 0u && reply_offset + reply->data_size <= raw_size)
    {
        const uint32_t copy = reply->data_size < out_capacity ? reply->data_size : out_capacity;
        std::memcpy(out_data, raw + reply_offset, copy);
    }
    return 1;
}

int main(int argc, char** argv)
{
    const char* map_name = nullptr;
    const char* req_name = nullptr;
    const char* rep_name = nullptr;
    const char* frame_name = nullptr;
    const char* plugin_path = nullptr;
    for (int i = 1; i + 1 < argc; i++)
    {
        if (std::strcmp(argv[i], "--map") == 0)
        {
            map_name = argv[++i];
        }
        else if (std::strcmp(argv[i], "--req") == 0)
        {
            req_name = argv[++i];
        }
        else if (std::strcmp(argv[i], "--rep") == 0)
        {
            rep_name = argv[++i];
        }
        else if (std::strcmp(argv[i], "--frame") == 0)
        {
            frame_name = argv[++i];
        }
    }
    if (argc >= 2)
    {
        plugin_path = argv[argc - 1];
    }
    if (map_name == nullptr || req_name == nullptr || rep_name == nullptr || frame_name == nullptr || plugin_path == nullptr)
    {
        std::fprintf(stderr, "usage: distimgui_broker --map <name> --req <event> --rep <event> --frame <name> <plugin>\n");
        return 2;
    }

    HANDLE mapping = OpenFileMappingA(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, map_name);
    HANDLE frame_mapping = OpenFileMappingA(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, frame_name);
    HANDLE req = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, req_name);
    HANDLE rep = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, rep_name);
    if (mapping == nullptr || frame_mapping == nullptr || req == nullptr || rep == nullptr)
    {
        std::fprintf(stderr, "broker: cannot open the shared objects\n");
        return 3;
    }
    g_shm = static_cast<distimgui_broker_shm*>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(distimgui_broker_shm)));
    g_frame = static_cast<uint8_t*>(MapViewOfFile(frame_mapping, FILE_MAP_ALL_ACCESS, 0, 0, DISTIMGUI_BROKER_FRAME_BLOCK_SIZE));
    if (g_shm == nullptr || g_frame == nullptr)
    {
        return 4;
    }
    g_req = req;
    g_rep = rep;

    g_shm->header.magic = DISTIMGUI_BROKER_MAGIC;
    g_shm->header.version = DISTIMGUI_BROKER_VERSION;
    g_shm->header.type = DISTIMGUI_BROKER_MSG_READY;
    g_shm->header.status = 0;
    SetEvent(g_rep);

    for (;;)
    {
        WaitForSingleObject(g_req, INFINITE);
        const uint32_t type = g_shm->header.type;
        if (type == DISTIMGUI_BROKER_MSG_QUIT)
        {
            break;
        }
        if (type == DISTIMGUI_BROKER_MSG_INIT)
        {
            distimgui_broker_init init;
            std::memcpy(&init, &g_shm->payload.init, sizeof(init));
            init.title[sizeof(init.title) - 1] = '\0';
            g_caps = init.caps;
            const char* reason = nullptr;
            int32_t code = 0;
            if (init.mode == DISTIMGUI_BROKER_MODE_DISPLAY)
            {
                g_display = distimgui_loader_display_plugin_open(plugin_path);
                if (g_display == nullptr)
                {
                    code = 10;
                    reason = distimgui_loader_error();
                }
                else
                {
                    distimgui_display_plugin_desc desc = {};
                    desc.struct_size = sizeof(desc);
                    desc.width = init.width;
                    desc.height = init.height;
                    desc.title = init.title;
                    desc.visible = init.visible;
                    code = distimgui_loader_display_plugin_init(g_display, &g_services, &desc, &reason);
                    g_display_ready = code == DISTIMGUI_PLUGIN_OK;
                }
            }
            else
            {
                g_widget = distimgui_loader_plugin_open(plugin_path);
                if (g_widget == nullptr)
                {
                    code = 10;
                    reason = distimgui_loader_error();
                }
                else
                {
                    code = distimgui_loader_plugin_init(g_widget, &g_services, &reason);
                }
            }
            distimgui_broker_response response;
            std::memset(&response, 0, sizeof(response));
            response.status = code;
            if (reason != nullptr)
            {
                std::strncpy(response.reason, reason, sizeof(response.reason) - 1);
            }
            g_shm->header.type = DISTIMGUI_BROKER_MSG_RESPONSE;
            g_shm->header.size = sizeof(response);
            std::memcpy(&g_shm->payload.response, &response, sizeof(response));
            SetEvent(g_rep);
            continue;
        }
        if (type == DISTIMGUI_BROKER_MSG_FRAME_BEGIN)
        {
            std::memset(&g_inputs, 0, sizeof(g_inputs));
            g_inputs.close_requested = 1;
            g_inputs.display_size[0] = 1.0f;
            g_inputs.display_size[1] = 1.0f;
            g_inputs.framebuffer_scale[0] = 1.0f;
            g_inputs.framebuffer_scale[1] = 1.0f;
            if (g_display != nullptr && g_display_ready)
            {
                g_inputs.close_requested = distimgui_loader_display_plugin_begin_frame(g_display) != 0 ? 1 : 0;
            }
            g_shm->header.type = DISTIMGUI_BROKER_MSG_RESPONSE;
            g_shm->header.size = sizeof(g_inputs);
            std::memcpy(&g_shm->payload.inputs, &g_inputs, sizeof(g_inputs));
            SetEvent(g_rep);
            continue;
        }
        if (type == DISTIMGUI_BROKER_MSG_FRAME_PRESENT)
        {
            PresentFrame();
            distimgui_broker_response response;
            std::memset(&response, 0, sizeof(response));
            response.status = g_display_ready ? 0 : 1;
            g_shm->header.type = DISTIMGUI_BROKER_MSG_RESPONSE;
            g_shm->header.size = sizeof(response);
            std::memcpy(&g_shm->payload.response, &response, sizeof(response));
            SetEvent(g_rep);
            continue;
        }
        if (type == DISTIMGUI_BROKER_MSG_CALL)
        {
            distimgui_broker_call_request call;
            std::memcpy(&call, &g_shm->payload.call, sizeof(call));
            call.module[sizeof(call.module) - 1] = '\0';
            call.function[sizeof(call.function) - 1] = '\0';
            if (call.arg_count > DISTIMGUI_BROKER_MAX_ARGS)
            {
                call.arg_count = DISTIMGUI_BROKER_MAX_ARGS;
            }
            distimgui_arg args[DISTIMGUI_BROKER_MAX_ARGS];
            void* storage[DISTIMGUI_BROKER_MAX_ARGS];
            std::memset(args, 0, sizeof(args));
            std::memset(storage, 0, sizeof(storage));
            ConvertArgs(call, args, storage);
            g_command_count = 0;
            int32_t result = 0;
            const int32_t code = distimgui_tunnel_dispatch(call.module, call.function, args, call.arg_count, &result);

            distimgui_broker_response response;
            std::memset(&response, 0, sizeof(response));
            response.status = code;
            response.result = result;
            response.command_count = g_command_count;
            response.out_arg_count = code == 0 ? call.arg_count : 0;
            if (code == 0)
            {
                CollectBackArgs(args, call.arg_count, response.out_args);
            }
            ReleaseArgs(args, call.arg_count, storage);
            for (uint32_t i = 0; i < g_command_count; i++)
            {
                response.commands[i] = g_commands[i];
            }
            g_shm->header.type = DISTIMGUI_BROKER_MSG_RESPONSE;
            g_shm->header.size = sizeof(response);
            std::memcpy(&g_shm->payload.response, &response, sizeof(response));
            SetEvent(g_rep);
            continue;
        }
        distimgui_broker_response response;
        std::memset(&response, 0, sizeof(response));
        response.status = -1;
        g_shm->header.type = DISTIMGUI_BROKER_MSG_RESPONSE;
        std::memcpy(&g_shm->payload.response, &response, sizeof(response));
        SetEvent(g_rep);
    }

    g_shutting_down = true;
    if (g_display != nullptr)
    {
        distimgui_loader_display_plugin_close(g_display);
    }
    if (g_widget != nullptr)
    {
        distimgui_loader_plugin_close(g_widget);
    }
    UnmapViewOfFile(g_frame);
    UnmapViewOfFile(g_shm);
    CloseHandle(frame_mapping);
    CloseHandle(mapping);
    CloseHandle(req);
    CloseHandle(rep);
    return 0;
}
