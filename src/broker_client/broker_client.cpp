#include "host/distimgui_broker.h"
#include "host/distimgui_broker_protocol.h"
#include "host/distimgui_host.h"
#include "host/distimgui_host_services.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

void BrokerUiDispatch(distimgui_broker_shm* shm, HANDLE req_event);

struct distimgui_broker
{
    HANDLE mapping;
    distimgui_broker_shm* shm;
    HANDLE frame_mapping;
    uint8_t* frame;
    HANDLE req;
    HANDLE rep;
    HANDLE process;
    uint32_t process_id;
    uint32_t seq;
    int32_t dead;
    char exe[512];
    char plugin[512];
    distimgui_render_caps caps;
    uint32_t mode;
    int32_t width;
    int32_t height;
    int32_t visible;
    char title[64];
};

namespace
{
uint32_t NextSequence(distimgui_broker* broker)
{
    return ++broker->seq;
}

uint32_t InteractAlign8(uint32_t value)
{
    return (value + 7u) & ~7u;
}

void HandleInteract(distimgui_broker* broker)
{
    distimgui_broker_interact request;
    std::memcpy(&request, &broker->shm->payload.interact, sizeof(request));
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    const distimgui_host_services* services = distimgui_host_services_instance();
    const uint32_t blob_offset = InteractAlign8(static_cast<uint32_t>(sizeof(distimgui_broker_interact)));
    const uint32_t blob_capacity = blob_offset < static_cast<uint32_t>(sizeof(broker->shm->payload.raw))
                                     ? static_cast<uint32_t>(sizeof(broker->shm->payload.raw)) - blob_offset
                                     : 0u;
    const uint8_t* blob = broker->shm->payload.raw + blob_offset;
    switch (request.op)
    {
        case DISTIMGUI_BROKER_OP_CURSOR_POS:
            services->get_cursor_screen_pos(services->user, &reply.f[0], &reply.f[1]);
            break;
        case DISTIMGUI_BROKER_OP_INVISIBLE_BUTTON:
        {
            int32_t hovered = 0;
            int32_t held = 0;
            int32_t clicked = 0;
            services->invisible_button(services->user, request.text, request.f[0], request.f[1], &hovered, &held, &clicked);
            reply.i[0] = clicked;
            reply.i[1] = hovered;
            reply.i[2] = held;
            break;
        }
        case DISTIMGUI_BROKER_OP_CALC_TEXT_SIZE:
            services->calc_text_size(services->user, request.text, static_cast<uint32_t>(request.i[0]), &reply.f[0], &reply.f[1]);
            break;
        case DISTIMGUI_BROKER_OP_COLOR_U32:
            reply.u = services->color_u32(services->user, request.f);
            break;
        case DISTIMGUI_BROKER_OP_GET_FRAME_HEIGHT:
            reply.f[0] = services->get_frame_height(services->user);
            break;
        case DISTIMGUI_BROKER_OP_IS_ITEM_HOVERED:
            reply.i[0] = services->is_item_hovered(services->user);
            break;
        case DISTIMGUI_BROKER_OP_IS_ITEM_ACTIVE:
            reply.i[0] = services->is_item_active(services->user);
            break;
        case DISTIMGUI_BROKER_OP_CONTENT_AVAIL:
            services->get_content_region_avail(services->user, &reply.f[0], &reply.f[1]);
            break;
        case DISTIMGUI_BROKER_OP_DUMMY:
            services->dummy(services->user, request.f[0], request.f[1]);
            break;
        case DISTIMGUI_BROKER_OP_PUSH_CLIP_RECT:
            services->push_clip_rect(services->user, request.f[0], request.f[1], request.f[2], request.f[3], request.i[0]);
            break;
        case DISTIMGUI_BROKER_OP_POP_CLIP_RECT:
            services->pop_clip_rect(services->user);
            break;
        case DISTIMGUI_BROKER_OP_TEXTURE_CREATE:
        {
            distimgui_texture_desc desc = {};
            desc.struct_size = sizeof(desc);
            desc.format = static_cast<uint32_t>(request.i[0]);
            desc.width = static_cast<uint32_t>(request.i[1]);
            desc.height = static_cast<uint32_t>(request.i[2]);
            desc.pixels_size = request.data_size;
            if (request.data_size <= sizeof(request.data))
            {
                desc.pixels = request.data;
            }
            else if (request.data_size <= blob_capacity)
            {
                desc.pixels = blob;
            }
            else
            {
                desc.pixels = nullptr;
            }
            if (desc.pixels_size != 0u && desc.pixels == nullptr)
            {
                reply.i[0] = 1;
                reply.u = 0;
                break;
            }
            distimgui_texture_id id = 0;
            reply.i[0] = services->texture_create(services->user, &desc, &id);
            reply.u = id;
            break;
        }
        case DISTIMGUI_BROKER_OP_TEXTURE_UPDATE:
        {
            const uint32_t pixels_size = static_cast<uint32_t>(request.i[0]);
            const void* pixels = request.data;
            if (pixels_size > sizeof(request.data))
            {
                pixels = pixels_size <= blob_capacity ? blob : nullptr;
            }
            if (pixels_size != 0u && pixels == nullptr)
            {
                reply.i[0] = 1;
                break;
            }
            reply.i[0] = services->texture_update(services->user, request.u, pixels, pixels_size);
            break;
        }
        case DISTIMGUI_BROKER_OP_TEXTURE_DESTROY:
            services->texture_destroy(services->user, request.u);
            break;
        case DISTIMGUI_BROKER_OP_KEY_FROM_NAME:
            reply.i[0] = services->key_from_name(services->user, request.text);
            break;
        case DISTIMGUI_BROKER_OP_GET_CLIPBOARD:
        {
            const uint32_t capacity = request.i[0] > 0 ? static_cast<uint32_t>(request.i[0]) : 0u;
            const uint32_t cap = capacity < sizeof(reply.text) ? capacity : static_cast<uint32_t>(sizeof(reply.text));
            const uint32_t length = services->io_get_clipboard(services->user, reply.text, cap);
            reply.i[0] = static_cast<int32_t>(length);
            break;
        }
        case DISTIMGUI_BROKER_OP_SET_CLIPBOARD:
            services->io_set_clipboard(services->user, request.text);
            reply.i[0] = 0;
            break;
        default:
            reply.i[0] = -1;
            break;
    }
    broker->shm->header.type = DISTIMGUI_BROKER_MSG_INTERACT_REPLY;
    broker->shm->header.seq = NextSequence(broker);
    std::memcpy(&broker->shm->payload.reply, &reply, sizeof(reply));
    SetEvent(broker->req);
}

DWORD WaitForRep(distimgui_broker* broker)
{
    if (broker->dead != 0 || broker->process == nullptr)
    {
        return WAIT_FAILED;
    }
    HANDLE handles[2] = {broker->rep, broker->process};
    const DWORD result = WaitForMultipleObjects(2, handles, FALSE, 15000);
    if (result == WAIT_OBJECT_0)
    {
        return WAIT_OBJECT_0;
    }
    if (result == WAIT_OBJECT_0 + 1)
    {
        broker->dead = 1; /* the broker process exited: answer instead of hanging */
    }
    return WAIT_FAILED;
}

bool WaitResponse(distimgui_broker* broker, distimgui_broker_response* response)
{
    for (;;)
    {
        const DWORD result = WaitForRep(broker);
        if (result != WAIT_OBJECT_0)
        {
            return false;
        }
        const uint32_t type = broker->shm->header.type;
        if (type == DISTIMGUI_BROKER_MSG_INTERACT)
        {
            HandleInteract(broker);
            continue;
        }
        if (type == DISTIMGUI_BROKER_MSG_UI_CALL)
        {
            BrokerUiDispatch(broker->shm, broker->req);
            continue;
        }
        if (type == DISTIMGUI_BROKER_MSG_RESPONSE)
        {
            std::memcpy(response, &broker->shm->payload.response, sizeof(*response));
            return true;
        }
        return false;
    }
}

void ReplayCommands(const distimgui_broker_response& response)
{
    const distimgui_host_services* services = distimgui_host_services_instance();
    for (uint32_t i = 0; i < response.command_count && i < DISTIMGUI_BROKER_MAX_COMMANDS; i++)
    {
        const distimgui_broker_command& c = response.commands[i];
        switch (c.op)
        {
            case DISTIMGUI_BROKER_CMD_RECT_FILLED:
                services->draw_rect_filled(services->user, c.f[0], c.f[1], c.f[2], c.f[3], c.col, c.f[4]);
                break;
            case DISTIMGUI_BROKER_CMD_RECT_FILLED_MULTI:
                services->draw_rect_filled_multi_color(services->user, c.f[0], c.f[1], c.f[2], c.f[3], c.col2[0], c.col2[1], c.col2[2], c.col2[3]);
                break;
            case DISTIMGUI_BROKER_CMD_RECT:
                services->draw_rect(services->user, c.f[0], c.f[1], c.f[2], c.f[3], c.col, c.f[4], c.f[5]);
                break;
            case DISTIMGUI_BROKER_CMD_LINE:
                services->draw_line(services->user, c.f[0], c.f[1], c.f[2], c.f[3], c.col, c.f[4]);
                break;
            case DISTIMGUI_BROKER_CMD_CIRCLE_FILLED:
                services->draw_circle_filled(services->user, c.f[0], c.f[1], c.f[2], c.col, static_cast<int32_t>(c.f[3]));
                break;
            case DISTIMGUI_BROKER_CMD_TEXT:
                services->draw_text(services->user, c.f[0], c.f[1], c.col, c.text, c.text_len);
                break;
            case DISTIMGUI_BROKER_CMD_PATH_ARC_TO:
                services->draw_path_arc_to(services->user, c.f[0], c.f[1], c.f[2], c.f[3], c.f[4], static_cast<int32_t>(c.f[5]));
                break;
            case DISTIMGUI_BROKER_CMD_PATH_STROKE:
                services->draw_path_stroke(services->user, c.col, static_cast<int32_t>(c.f[0]), c.f[1]);
                break;
            case DISTIMGUI_BROKER_CMD_IMAGE:
                services->draw_image(services->user, c.texture, c.f[0], c.f[1], c.f[2], c.f[3], c.f[4], c.f[5], c.f[6], c.f[7], c.col);
                break;
            default:
                break;
        }
    }
}

void WriteBackArgs(const distimgui_arg* args, uint32_t count, const distimgui_broker_response& response)
{
    const uint32_t limit = count < response.out_arg_count ? count : response.out_arg_count;
    for (uint32_t i = 0; i < limit; i++)
    {
        if (args[i].value == nullptr || response.out_args[i].kind != args[i].kind)
        {
            continue;
        }
        const distimgui_broker_arg& source = response.out_args[i];
        switch (args[i].kind)
        {
            case DISTIMGUI_ARG_INT:
            case DISTIMGUI_ARG_BOOL:
                *static_cast<int32_t*>(args[i].value) = static_cast<int32_t>(source.u.i);
                break;
            case DISTIMGUI_ARG_FLOAT:
                *static_cast<float*>(args[i].value) = static_cast<float>(source.u.d);
                break;
            case DISTIMGUI_ARG_DOUBLE:
                *static_cast<double*>(args[i].value) = source.u.d;
                break;
            case DISTIMGUI_ARG_VEC2:
            case DISTIMGUI_ARG_VEC4:
            case DISTIMGUI_ARG_FLOATS:
            {
                float* target = static_cast<float*>(args[i].value);
                const uint32_t values = args[i].kind == DISTIMGUI_ARG_VEC2 ? 2u
                                      : args[i].kind == DISTIMGUI_ARG_VEC4 ? 4u
                                                                           : (args[i].count < 4u ? args[i].count : 4u);
                for (uint32_t k = 0; k < values; k++)
                {
                    target[k] = source.u.v[k];
                }
                break;
            }
            default:
                break;
        }
    }
}

void SerializeArgs(const distimgui_arg* args, uint32_t count, distimgui_broker_call_request& call)
{
    call.arg_count = count < DISTIMGUI_BROKER_MAX_ARGS ? count : DISTIMGUI_BROKER_MAX_ARGS;
    for (uint32_t i = 0; i < call.arg_count; i++)
    {
        distimgui_broker_arg& target = call.args[i];
        std::memset(&target, 0, sizeof(target));
        target.kind = args[i].kind;
        target.count = args[i].count;
        switch (args[i].kind)
        {
            case DISTIMGUI_ARG_INT:
            case DISTIMGUI_ARG_BOOL:
                target.u.i = args[i].value != nullptr ? *static_cast<int32_t*>(args[i].value) : 0;
                break;
            case DISTIMGUI_ARG_FLOAT:
                target.u.d = args[i].value != nullptr ? static_cast<double>(*static_cast<float*>(args[i].value)) : 0.0;
                break;
            case DISTIMGUI_ARG_DOUBLE:
                target.u.d = args[i].value != nullptr ? *static_cast<double*>(args[i].value) : 0.0;
                break;
            case DISTIMGUI_ARG_STR:
                if (args[i].value != nullptr)
                {
                    std::strncpy(target.u.s, static_cast<const char*>(args[i].value), sizeof(target.u.s) - 1);
                }
                break;
            case DISTIMGUI_ARG_VEC2:
            case DISTIMGUI_ARG_VEC4:
            case DISTIMGUI_ARG_FLOATS:
            {
                const float* source = static_cast<const float*>(args[i].value);
                const uint32_t values = args[i].kind == DISTIMGUI_ARG_VEC2 ? 2u
                                      : args[i].kind == DISTIMGUI_ARG_VEC4 ? 4u
                                                                           : (args[i].count < 4u ? args[i].count : 4u);
                for (uint32_t k = 0; k < values && source != nullptr; k++)
                {
                    target.u.v[k] = source[k];
                }
                break;
            }
            case DISTIMGUI_ARG_PTR:
                target.u.i = static_cast<int64_t>(reinterpret_cast<uintptr_t>(args[i].value));
                break;
            default:
                break;
        }
    }
}
}  // namespace

static distimgui_broker* StartCommon(const char* broker_exe,
                                     const char* plugin_path,
                                     const distimgui_render_caps* caps,
                                     uint32_t mode,
                                     int32_t width,
                                     int32_t height,
                                     const char* title,
                                     int32_t visible,
                                     const char** reason)
{
    if (reason != nullptr)
    {
        *reason = "";
    }
    if (broker_exe == nullptr || plugin_path == nullptr)
    {
        if (reason != nullptr)
        {
            *reason = "broker executable or plugin path is null";
        }
        return nullptr;
    }
    static unsigned int counter = 0;
    counter++;
    char map_name[96];
    char req_name[96];
    char rep_name[96];
    char frame_name[96];
    std::snprintf(map_name, sizeof(map_name), "Local\\distimgui_broker_shm_%lu_%u", static_cast<unsigned long>(GetCurrentProcessId()), counter);
    std::snprintf(req_name, sizeof(req_name), "Local\\distimgui_broker_req_%lu_%u", static_cast<unsigned long>(GetCurrentProcessId()), counter);
    std::snprintf(rep_name, sizeof(rep_name), "Local\\distimgui_broker_rep_%lu_%u", static_cast<unsigned long>(GetCurrentProcessId()), counter);
    std::snprintf(frame_name, sizeof(frame_name), "Local\\distimgui_broker_frame_%lu_%u", static_cast<unsigned long>(GetCurrentProcessId()), counter);

    HANDLE mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(distimgui_broker_shm), map_name);
    HANDLE frame_mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, DISTIMGUI_BROKER_FRAME_BLOCK_SIZE, frame_name);
    HANDLE req = CreateEventA(nullptr, FALSE, FALSE, req_name);
    HANDLE rep = CreateEventA(nullptr, FALSE, FALSE, rep_name);
    distimgui_broker_shm* shm =
        mapping != nullptr ? static_cast<distimgui_broker_shm*>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(distimgui_broker_shm)))
                           : nullptr;
    uint8_t* frame = frame_mapping != nullptr
                       ? static_cast<uint8_t*>(MapViewOfFile(frame_mapping, FILE_MAP_ALL_ACCESS, 0, 0, DISTIMGUI_BROKER_FRAME_BLOCK_SIZE))
                       : nullptr;
    if (mapping == nullptr || frame_mapping == nullptr || req == nullptr || rep == nullptr || shm == nullptr || frame == nullptr)
    {
        if (reason != nullptr)
        {
            *reason = "cannot create the shared memory or events";
        }
        return nullptr;
    }
    std::memset(shm, 0, sizeof(distimgui_broker_shm));

    std::string command_line = std::string("\"") + broker_exe + "\" --map \"" + map_name + "\" --req \"" + req_name + "\" --rep \"" + rep_name +
                               "\" --frame \"" + frame_name + "\" \"" + plugin_path + "\"";
    STARTUPINFOA startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (CreateProcessA(nullptr, &command_line[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process) == 0)
    {
        if (reason != nullptr)
        {
            *reason = "cannot start the broker process";
        }
        return nullptr;
    }

    distimgui_broker* broker = new distimgui_broker();
    broker->mapping = mapping;
    broker->shm = shm;
    broker->frame_mapping = frame_mapping;
    broker->frame = frame;
    broker->req = req;
    broker->rep = rep;
    broker->process = process.hProcess;
    broker->process_id = process.dwProcessId;
    broker->seq = 0;
    broker->dead = 0;
    std::snprintf(broker->exe, sizeof(broker->exe), "%s", broker_exe);
    std::snprintf(broker->plugin, sizeof(broker->plugin), "%s", plugin_path);
    broker->caps = caps != nullptr ? *caps : distimgui_render_caps();
    broker->mode = mode;
    broker->width = width;
    broker->height = height;
    broker->visible = visible;
    std::snprintf(broker->title, sizeof(broker->title), "%s", title != nullptr ? title : "");
    CloseHandle(process.hThread);

    if (WaitForSingleObject(rep, 15000) != WAIT_OBJECT_0 || shm->header.type != DISTIMGUI_BROKER_MSG_READY || shm->header.status != 0)
    {
        if (reason != nullptr)
        {
            *reason = "broker did not report ready";
        }
        distimgui_broker_stop(broker);
        return nullptr;
    }

    distimgui_broker_init init;
    std::memset(&init, 0, sizeof(init));
    if (caps != nullptr)
    {
        init.caps = *caps;
    }
    init.mode = mode;
    init.width = width;
    init.height = height;
    init.visible = visible;
    if (title != nullptr)
    {
        std::strncpy(init.title, title, sizeof(init.title) - 1);
    }
    shm->header.type = DISTIMGUI_BROKER_MSG_INIT;
    shm->header.seq = NextSequence(broker);
    shm->header.size = sizeof(init);
    std::memcpy(&shm->payload.init, &init, sizeof(init));
    SetEvent(req);
    distimgui_broker_response response;
    if (!WaitResponse(broker, &response) || response.status != 0)
    {
        if (reason != nullptr)
        {
            *reason = response.reason[0] != '\0' ? response.reason : "plugin init failed in the broker";
        }
        distimgui_broker_stop(broker);
        return nullptr;
    }
    return broker;
}

extern "C" distimgui_broker*
distimgui_broker_start(const char* broker_exe, const char* plugin_path, const distimgui_render_caps* caps, const char** reason)
{
    return StartCommon(broker_exe, plugin_path, caps, DISTIMGUI_BROKER_MODE_WIDGET, 0, 0, nullptr, 0, reason);
}

extern "C" distimgui_broker* distimgui_broker_start_display(const char* broker_exe,
                                                            const char* display_plugin,
                                                            const distimgui_render_caps* caps,
                                                            int32_t width,
                                                            int32_t height,
                                                            const char* title,
                                                            int32_t visible,
                                                            const char** reason)
{
    return StartCommon(broker_exe, display_plugin, caps, DISTIMGUI_BROKER_MODE_DISPLAY, width, height, title, visible, reason);
}

static void ReleaseBrokerObjects(distimgui_broker* broker)
{
    if (broker->process != nullptr)
    {
        if (WaitForSingleObject(broker->process, 2000) != WAIT_OBJECT_0)
        {
            TerminateProcess(broker->process, 1);
            WaitForSingleObject(broker->process, 2000);
        }
        CloseHandle(broker->process);
        broker->process = nullptr;
    }
    if (broker->shm != nullptr)
    {
        UnmapViewOfFile(broker->shm);
        broker->shm = nullptr;
    }
    if (broker->frame != nullptr)
    {
        UnmapViewOfFile(broker->frame);
        broker->frame = nullptr;
    }
    if (broker->mapping != nullptr)
    {
        CloseHandle(broker->mapping);
        broker->mapping = nullptr;
    }
    if (broker->frame_mapping != nullptr)
    {
        CloseHandle(broker->frame_mapping);
        broker->frame_mapping = nullptr;
    }
    if (broker->req != nullptr)
    {
        CloseHandle(broker->req);
        broker->req = nullptr;
    }
    if (broker->rep != nullptr)
    {
        CloseHandle(broker->rep);
        broker->rep = nullptr;
    }
    broker->process_id = 0;
}

extern "C" void distimgui_broker_stop(distimgui_broker* broker)
{
    if (broker == nullptr)
    {
        return;
    }
    if (broker->dead == 0 && broker->shm != nullptr && broker->req != nullptr)
    {
        broker->shm->header.type = DISTIMGUI_BROKER_MSG_QUIT;
        SetEvent(broker->req);
    }
    ReleaseBrokerObjects(broker);
    delete broker;
}

extern "C" int32_t
distimgui_broker_call(distimgui_broker* broker, const char* module, const char* function, distimgui_arg* args, uint32_t count, int32_t* result)
{
    if (broker == nullptr || module == nullptr || function == nullptr)
    {
        return -1;
    }
    distimgui_broker_call_request call;
    std::memset(&call, 0, sizeof(call));
    std::strncpy(call.module, module, sizeof(call.module) - 1);
    std::strncpy(call.function, function, sizeof(call.function) - 1);
    SerializeArgs(args, count, call);
    broker->shm->header.type = DISTIMGUI_BROKER_MSG_CALL;
    broker->shm->header.seq = NextSequence(broker);
    broker->shm->header.size = sizeof(call);
    std::memcpy(&broker->shm->payload.call, &call, sizeof(call));
    SetEvent(broker->req);

    distimgui_broker_response response;
    std::memset(&response, 0, sizeof(response));
    if (!WaitResponse(broker, &response))
    {
        return broker->dead != 0 ? DISTIMGUI_BROKER_STATUS_DEAD : DISTIMGUI_BROKER_STATUS_TIMEOUT;
    }
    if (response.status == 0)
    {
        ReplayCommands(response);
        WriteBackArgs(args, count, response);
    }
    if (result != nullptr)
    {
        *result = response.result;
    }
    return response.status;
}

extern "C" uint32_t distimgui_broker_process_id(const distimgui_broker* broker)
{
    return broker != nullptr ? broker->process_id : 0;
}

extern "C" int32_t distimgui_broker_alive(const distimgui_broker* broker)
{
    if (broker == nullptr || broker->dead != 0 || broker->process == nullptr)
    {
        return 0;
    }
    return WaitForSingleObject(broker->process, 0) == WAIT_TIMEOUT ? 1 : 0;
}

extern "C" int32_t distimgui_broker_restart(distimgui_broker* broker)
{
    if (broker == nullptr)
    {
        return 1;
    }
    if (broker->process != nullptr && broker->dead == 0)
    {
        broker->shm->header.type = DISTIMGUI_BROKER_MSG_QUIT;
        SetEvent(broker->req);
    }
    ReleaseBrokerObjects(broker);
    broker->dead = 1;
    const char* reason = nullptr;
    distimgui_broker* fresh =
        StartCommon(broker->exe, broker->plugin, &broker->caps, broker->mode, broker->width, broker->height, broker->title, broker->visible, &reason);
    if (fresh == nullptr)
    {
        return 1;
    }
    broker->mapping = fresh->mapping;
    broker->shm = fresh->shm;
    broker->frame_mapping = fresh->frame_mapping;
    broker->frame = fresh->frame;
    broker->req = fresh->req;
    broker->rep = fresh->rep;
    broker->process = fresh->process;
    broker->process_id = fresh->process_id;
    broker->seq = 0;
    broker->dead = 0;
    fresh->mapping = nullptr;
    fresh->shm = nullptr;
    fresh->frame_mapping = nullptr;
    fresh->frame = nullptr;
    fresh->req = nullptr;
    fresh->rep = nullptr;
    fresh->process = nullptr;
    delete fresh;
    if (broker->mode == DISTIMGUI_BROKER_MODE_DISPLAY)
    {
        /* The new display plugin has a fresh renderer: re-send every texture with the next frame. */
        distimgui_host_services_invalidate_textures();
    }
    return 0;
}
static uint32_t Align8(uint32_t value)
{
    return (value + 7u) & ~7u;
}

static bool WaitInputs(distimgui_broker* broker, distimgui_broker_inputs* inputs)
{
    for (;;)
    {
        if (WaitForRep(broker) != WAIT_OBJECT_0)
        {
            return false;
        }
        const uint32_t type = broker->shm->header.type;
        if (type == DISTIMGUI_BROKER_MSG_INTERACT)
        {
            HandleInteract(broker);
            continue;
        }
        if (type == DISTIMGUI_BROKER_MSG_UI_CALL)
        {
            BrokerUiDispatch(broker->shm, broker->req);
            continue;
        }
        if (type == DISTIMGUI_BROKER_MSG_RESPONSE)
        {
            std::memcpy(inputs, &broker->shm->payload.inputs, sizeof(*inputs));
            return true;
        }
        return false;
    }
}

extern "C" int32_t distimgui_broker_begin_frame(distimgui_broker* broker)
{
    if (broker == nullptr)
    {
        return 1;
    }
    broker->shm->header.type = DISTIMGUI_BROKER_MSG_FRAME_BEGIN;
    broker->shm->header.seq = NextSequence(broker);
    SetEvent(broker->req);
    distimgui_broker_inputs inputs;
    std::memset(&inputs, 0, sizeof(inputs));
    if (!WaitInputs(broker, &inputs))
    {
        return 1;
    }
    const distimgui_host_services* services = distimgui_host_services_instance();
    if (inputs.display_size[0] > 0.0f && inputs.display_size[1] > 0.0f)
    {
        services->io_set_display_size(services->user, inputs.display_size[0], inputs.display_size[1]);
    }
    if (services->io_set_framebuffer_scale != nullptr && inputs.framebuffer_scale[0] > 0.0f && inputs.framebuffer_scale[1] > 0.0f)
    {
        services->io_set_framebuffer_scale(services->user, inputs.framebuffer_scale[0], inputs.framebuffer_scale[1]);
    }
    if (inputs.has_mouse != 0)
    {
        services->io_add_mouse_pos(services->user, inputs.mouse_x, inputs.mouse_y);
    }
    for (int button = 0; button < 3; button++)
    {
        services->io_add_mouse_button(services->user, button, inputs.mouse_buttons[button]);
    }
    if (inputs.wheel_x != 0.0f || inputs.wheel_y != 0.0f)
    {
        services->io_add_mouse_wheel(services->user, inputs.wheel_x, inputs.wheel_y);
    }
    if (inputs.char_count != 0)
    {
        services->io_add_input_chars(services->user, inputs.chars, inputs.char_count);
    }
    for (uint32_t i = 0; i < inputs.key_count; i++)
    {
        services->io_add_key(services->user, inputs.keys[i].key, inputs.keys[i].down);
    }
    return inputs.close_requested != 0 ? 1 : 0;
}

extern "C" int32_t distimgui_broker_present(distimgui_broker* broker)
{
    if (broker == nullptr || broker->frame == nullptr)
    {
        return 1;
    }
    distimgui_draw_data mirror;
    std::memset(&mirror, 0, sizeof(mirror));
    mirror.struct_size = sizeof(mirror);
    if (distimgui_host_services_capture_frame(&mirror) != 0)
    {
        return 1;
    }
    uint8_t* block = broker->frame;
    distimgui_broker_frame_header* header = reinterpret_cast<distimgui_broker_frame_header*>(block);
    std::memset(header, 0, sizeof(*header));
    header->magic = DISTIMGUI_BROKER_FRAME_MAGIC;
    header->version = DISTIMGUI_BROKER_VERSION;
    header->list_count = mirror.list_count;
    header->texture_count = mirror.texture_count;
    for (int i = 0; i < 2; i++)
    {
        header->display_pos[i] = mirror.display_pos[i];
        header->display_size[i] = mirror.display_size[i];
        header->framebuffer_scale[i] = mirror.framebuffer_scale[i];
    }
    uint32_t cursor = Align8(static_cast<uint32_t>(sizeof(*header)));
    header->list_offset = cursor;
    cursor = Align8(cursor + mirror.list_count * static_cast<uint32_t>(sizeof(distimgui_broker_frame_list)));
    header->texture_offset = cursor;
    cursor = Align8(cursor + mirror.texture_count * static_cast<uint32_t>(sizeof(distimgui_broker_frame_texture)));

    distimgui_broker_frame_list* frame_lists = reinterpret_cast<distimgui_broker_frame_list*>(block + header->list_offset);
    for (uint32_t i = 0; i < mirror.list_count; i++)
    {
        const distimgui_draw_list& source = mirror.lists[i];
        distimgui_broker_frame_list& target = frame_lists[i];
        std::memset(&target, 0, sizeof(target));
        target.vertex_count = source.vertex_count;
        target.index_count = source.index_count;
        target.index_size = source.index_size;
        target.cmd_count = source.cmd_count;
        target.vertex_offset = cursor;
        if (source.vertex_count != 0 && source.verts != nullptr)
        {
            const uint32_t bytes = source.vertex_count * static_cast<uint32_t>(sizeof(distimgui_draw_vert));
            if (cursor + bytes > DISTIMGUI_BROKER_FRAME_BLOCK_SIZE)
            {
                return 2;
            }
            std::memcpy(block + cursor, source.verts, bytes);
            cursor = Align8(cursor + bytes);
        }
        target.index_offset = cursor;
        if (source.index_count != 0 && source.indices != nullptr)
        {
            const uint32_t bytes = source.index_count * source.index_size;
            if (cursor + bytes > DISTIMGUI_BROKER_FRAME_BLOCK_SIZE)
            {
                return 2;
            }
            std::memcpy(block + cursor, source.indices, bytes);
            cursor = Align8(cursor + bytes);
        }
        target.cmd_offset = cursor;
        if (source.cmd_count != 0 && source.cmds != nullptr)
        {
            const uint32_t bytes = source.cmd_count * static_cast<uint32_t>(sizeof(distimgui_draw_cmd));
            if (cursor + bytes > DISTIMGUI_BROKER_FRAME_BLOCK_SIZE)
            {
                return 2;
            }
            std::memcpy(block + cursor, source.cmds, bytes);
            cursor = Align8(cursor + bytes);
        }
    }
    distimgui_broker_frame_texture* frame_textures = reinterpret_cast<distimgui_broker_frame_texture*>(block + header->texture_offset);
    for (uint32_t i = 0; i < mirror.texture_count; i++)
    {
        const distimgui_texture_update& source = mirror.textures[i];
        distimgui_broker_frame_texture& target = frame_textures[i];
        std::memset(&target, 0, sizeof(target));
        target.status = source.status;
        target.format = source.format;
        target.width = source.width;
        target.height = source.height;
        target.pixels_size = source.pixels_size;
        target.key = source.key;
        if (source.pixels != nullptr && source.pixels_size != 0)
        {
            if (cursor + source.pixels_size > DISTIMGUI_BROKER_FRAME_BLOCK_SIZE)
            {
                return 2;
            }
            target.pixels_offset = cursor;
            std::memcpy(block + cursor, source.pixels, source.pixels_size);
            cursor = Align8(cursor + source.pixels_size);
        }
    }
    header->total_size = cursor;

    broker->shm->header.type = DISTIMGUI_BROKER_MSG_FRAME_PRESENT;
    broker->shm->header.seq = NextSequence(broker);
    SetEvent(broker->req);
    distimgui_broker_response response;
    std::memset(&response, 0, sizeof(response));
    if (!WaitResponse(broker, &response))
    {
        return 3;
    }
    if (response.status == 0)
    {
        const distimgui_host_services* services = distimgui_host_services_instance();
        services->textures_processed(services->user);
    }
    return response.status;
}
