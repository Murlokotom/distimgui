// Plugin broker process (ADR 0018, doc/16 section 9, stage E-1): loads an isolated plugin, serves
// its host-service calls through the shared-memory protocol and forwards widget calls by name.
// It links no Dear ImGui: everything that needs ImGui state is an INTERACT round trip to the host.

#include "host/distimgui_broker_protocol.h"
#include "host/distimgui_host.h"
#include "host/distimgui_plugin.h"
#include "loader/distimgui_loader.h"
#include "tunnel/distimgui_tunnel.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
distimgui_broker_shm* g_shm = nullptr;
HANDLE g_req = nullptr;
HANDLE g_rep = nullptr;
distimgui_render_caps g_caps = {};
distimgui_broker_command g_commands[DISTIMGUI_BROKER_MAX_COMMANDS];
uint32_t g_command_count = 0;
bool g_shutting_down = false;

void Interact(const distimgui_broker_interact& request, distimgui_broker_interact_reply* reply)
{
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
    if (desc == nullptr || out_id == nullptr || desc->pixels_size > sizeof(distimgui_broker_interact::data))
    {
        return 1;
    }
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_TEXTURE_CREATE);
    request.i[0] = static_cast<int32_t>(desc->format);
    request.i[1] = static_cast<int32_t>(desc->width);
    request.i[2] = static_cast<int32_t>(desc->height);
    request.data_size = desc->pixels_size;
    if (desc->pixels != nullptr && desc->pixels_size != 0)
    {
        std::memcpy(request.data, desc->pixels, desc->pixels_size);
    }
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
    *out_id = reply.u;
    return reply.i[0];
}

int32_t ShimTextureUpdate(void* /*user*/, distimgui_texture_id texture, const void* pixels, uint32_t pixels_size)
{
    if (pixels_size > sizeof(distimgui_broker_interact::data))
    {
        return 1;
    }
    distimgui_broker_interact request = MakeInteract(DISTIMGUI_BROKER_OP_TEXTURE_UPDATE);
    request.u = texture;
    request.i[0] = static_cast<int32_t>(pixels_size);
    if (pixels != nullptr && pixels_size != 0)
    {
        std::memcpy(request.data, pixels, pixels_size);
    }
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    Interact(request, &reply);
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
    nullptr, /* io_add_mouse_pos: display plugins are stage E-2 */
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
};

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

void ReleaseArgs(uint32_t count, void** storage)
{
    for (uint32_t i = 0; i < count; i++)
    {
        delete[] static_cast<char*>(storage[i]);
        storage[i] = nullptr;
    }
}
}  // namespace

int main(int argc, char** argv)
{
    const char* map_name = nullptr;
    const char* req_name = nullptr;
    const char* rep_name = nullptr;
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
    }
    if (argc >= 2)
    {
        plugin_path = argv[argc - 1];
    }
    if (map_name == nullptr || req_name == nullptr || rep_name == nullptr || plugin_path == nullptr)
    {
        std::fprintf(stderr, "usage: distimgui_broker --map <name> --req <event> --rep <event> <plugin>\n");
        return 2;
    }

    HANDLE mapping = OpenFileMappingA(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, map_name);
    HANDLE req = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, req_name);
    HANDLE rep = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, rep_name);
    if (mapping == nullptr || req == nullptr || rep == nullptr)
    {
        std::fprintf(stderr, "broker: cannot open the shared objects\n");
        return 3;
    }
    g_shm = static_cast<distimgui_broker_shm*>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(distimgui_broker_shm)));
    if (g_shm == nullptr)
    {
        return 4;
    }
    g_req = req;
    g_rep = rep;

    distimgui_plugin_handle* plugin = distimgui_loader_plugin_open(plugin_path);
    const char* startup_error = plugin == nullptr ? distimgui_loader_error() : "";
    g_shm->header.magic = DISTIMGUI_BROKER_MAGIC;
    g_shm->header.version = DISTIMGUI_BROKER_VERSION;
    g_shm->header.type = DISTIMGUI_BROKER_MSG_READY;
    g_shm->header.status = plugin != nullptr ? 0 : 1;
    std::memset(&g_shm->payload.response, 0, sizeof(g_shm->payload.response));
    std::strncpy(g_shm->payload.response.reason, startup_error, sizeof(g_shm->payload.response.reason) - 1);
    SetEvent(g_rep);

    if (plugin != nullptr)
    {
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
                g_caps = g_shm->payload.init.caps;
                const char* reason = nullptr;
                const int32_t code = distimgui_loader_plugin_init(plugin, &g_services, &reason);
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
                ReleaseArgs(call.arg_count, storage);

                distimgui_broker_response response;
                std::memset(&response, 0, sizeof(response));
                response.status = code;
                response.result = result;
                response.command_count = g_command_count;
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
            /* Unknown message: answer with an error so the host never hangs. */
            distimgui_broker_response response;
            std::memset(&response, 0, sizeof(response));
            response.status = -1;
            g_shm->header.type = DISTIMGUI_BROKER_MSG_RESPONSE;
            std::memcpy(&g_shm->payload.response, &response, sizeof(response));
            SetEvent(g_rep);
        }
        g_shutting_down = true;
        distimgui_loader_plugin_close(plugin);
    }

    UnmapViewOfFile(g_shm);
    CloseHandle(mapping);
    CloseHandle(req);
    CloseHandle(rep);
    return 0;
}
