#include "host/distimgui_broker.h"
#include "host/distimgui_broker_protocol.h"
#include "host/distimgui_host.h"
#include "host/distimgui_host_services.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

struct distimgui_broker
{
    HANDLE mapping;
    distimgui_broker_shm* shm;
    HANDLE req;
    HANDLE rep;
    HANDLE process;
    uint32_t process_id;
    uint32_t seq;
};

namespace
{
uint32_t NextSequence(distimgui_broker* broker)
{
    return ++broker->seq;
}

void HandleInteract(distimgui_broker* broker)
{
    distimgui_broker_interact request;
    std::memcpy(&request, &broker->shm->payload.interact, sizeof(request));
    distimgui_broker_interact_reply reply;
    std::memset(&reply, 0, sizeof(reply));
    const distimgui_host_services* services = distimgui_host_services_instance();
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
            desc.pixels = request.data;
            desc.pixels_size = request.data_size;
            distimgui_texture_id id = 0;
            reply.i[0] = services->texture_create(services->user, &desc, &id);
            reply.u = id;
            break;
        }
        case DISTIMGUI_BROKER_OP_TEXTURE_UPDATE:
            reply.i[0] = services->texture_update(services->user, request.u, request.data, static_cast<uint32_t>(request.i[0]));
            break;
        case DISTIMGUI_BROKER_OP_TEXTURE_DESTROY:
            services->texture_destroy(services->user, request.u);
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

bool WaitResponse(distimgui_broker* broker, distimgui_broker_response* response)
{
    for (;;)
    {
        const DWORD result = WaitForSingleObject(broker->rep, 15000);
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

extern "C" distimgui_broker*
distimgui_broker_start(const char* broker_exe, const char* plugin_path, const distimgui_render_caps* caps, const char** reason)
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
    std::snprintf(map_name, sizeof(map_name), "Local\\distimgui_broker_shm_%lu_%u", static_cast<unsigned long>(GetCurrentProcessId()), counter);
    std::snprintf(req_name, sizeof(req_name), "Local\\distimgui_broker_req_%lu_%u", static_cast<unsigned long>(GetCurrentProcessId()), counter);
    std::snprintf(rep_name, sizeof(rep_name), "Local\\distimgui_broker_rep_%lu_%u", static_cast<unsigned long>(GetCurrentProcessId()), counter);

    HANDLE mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(distimgui_broker_shm), map_name);
    HANDLE req = CreateEventA(nullptr, FALSE, FALSE, req_name);
    HANDLE rep = CreateEventA(nullptr, FALSE, FALSE, rep_name);
    distimgui_broker_shm* shm =
        mapping != nullptr ? static_cast<distimgui_broker_shm*>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(distimgui_broker_shm)))
                           : nullptr;
    if (mapping == nullptr || req == nullptr || rep == nullptr || shm == nullptr)
    {
        if (reason != nullptr)
        {
            *reason = "cannot create the shared memory or events";
        }
        return nullptr;
    }
    std::memset(shm, 0, sizeof(distimgui_broker_shm));

    std::string command_line = std::string("\"") + broker_exe + "\" --map \"" + map_name + "\" --req \"" + req_name + "\" --rep \"" + rep_name +
                               "\" \"" + plugin_path + "\"";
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
    broker->req = req;
    broker->rep = rep;
    broker->process = process.hProcess;
    broker->process_id = process.dwProcessId;
    broker->seq = 0;
    CloseHandle(process.hThread);

    // READY
    if (WaitForSingleObject(rep, 15000) != WAIT_OBJECT_0 || shm->header.type != DISTIMGUI_BROKER_MSG_READY || shm->header.status != 0)
    {
        if (reason != nullptr)
        {
            *reason = shm->payload.response.reason[0] != '\0' ? shm->payload.response.reason : "broker did not report ready";
        }
        distimgui_broker_stop(broker);
        return nullptr;
    }

    // INIT with the host capabilities
    distimgui_broker_init init;
    std::memset(&init, 0, sizeof(init));
    if (caps != nullptr)
    {
        init.caps = *caps;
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

extern "C" void distimgui_broker_stop(distimgui_broker* broker)
{
    if (broker == nullptr)
    {
        return;
    }
    if (broker->shm != nullptr)
    {
        broker->shm->header.type = DISTIMGUI_BROKER_MSG_QUIT;
        SetEvent(broker->req);
    }
    if (broker->process != nullptr)
    {
        if (WaitForSingleObject(broker->process, 2000) != WAIT_OBJECT_0)
        {
            TerminateProcess(broker->process, 1);
        }
        CloseHandle(broker->process);
    }
    if (broker->shm != nullptr)
    {
        UnmapViewOfFile(broker->shm);
    }
    if (broker->mapping != nullptr)
    {
        CloseHandle(broker->mapping);
    }
    if (broker->req != nullptr)
    {
        CloseHandle(broker->req);
    }
    if (broker->rep != nullptr)
    {
        CloseHandle(broker->rep);
    }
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
        return -2;
    }
    if (response.status == 0)
    {
        ReplayCommands(response);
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
