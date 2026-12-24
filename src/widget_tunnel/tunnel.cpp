#include "tunnel/distimgui_tunnel.h"

#include <cstdio>
#include <cstring>
#include <vector>

struct distimgui_call
{
    const char* module;
    const char* function;
    std::vector<distimgui_arg> args;
    char error[256];
};

namespace
{
distimgui_dispatch_fn g_dispatch = nullptr;
distimgui_describe_fn g_describe = nullptr;

void SetError(distimgui_call* call, int code)
{
    if (call == nullptr)
    {
        return;
    }
    const char* message = "ok";
    switch (code)
    {
        case DISTIMGUI_CALL_NO_BACKEND:
            message = "no tunnel backend installed (distimgui_call_set_backend)";
            break;
        case DISTIMGUI_CALL_UNKNOWN_FUNCTION:
            message = "unknown function";
            break;
        case DISTIMGUI_CALL_TOO_FEW_ARGS:
            message = "too few arguments";
            break;
        case DISTIMGUI_CALL_TOO_MANY_ARGS:
            message = "too many arguments";
            break;
        case DISTIMGUI_CALL_KIND_MISMATCH:
            message = "argument kind mismatch";
            break;
        default:
            break;
    }
    std::snprintf(call->error, sizeof(call->error), "%s", message);
}

void Push(distimgui_call* call, uint32_t kind, void* value, uint32_t count, uint32_t capacity)
{
    if (call == nullptr)
    {
        return;
    }
    distimgui_arg arg = {};
    arg.kind = kind;
    arg.count = count;
    arg.value = value;
    arg.capacity = capacity;
    call->args.push_back(arg);
}
}  // namespace

extern "C" void distimgui_call_set_backend(distimgui_dispatch_fn dispatch, distimgui_describe_fn describe)
{
    g_dispatch = dispatch;
    g_describe = describe;
}

extern "C" distimgui_call* distimgui_call_begin(const char* module, const char* function)
{
    if (function == nullptr)
    {
        return nullptr;
    }
    distimgui_call* call = new distimgui_call();
    call->module = module != nullptr ? module : "imgui";
    call->function = function;
    call->args.reserve(12);
    call->error[0] = '\0';
    return call;
}

extern "C" void distimgui_call_push_int(distimgui_call* call, int* value)
{
    Push(call, DISTIMGUI_ARG_INT, value, 0, 0);
}

extern "C" void distimgui_call_push_float(distimgui_call* call, float* value)
{
    Push(call, DISTIMGUI_ARG_FLOAT, value, 0, 0);
}

extern "C" void distimgui_call_push_double(distimgui_call* call, double* value)
{
    Push(call, DISTIMGUI_ARG_DOUBLE, value, 0, 0);
}

extern "C" void distimgui_call_push_bool(distimgui_call* call, int* value)
{
    Push(call, DISTIMGUI_ARG_BOOL, value, 0, 0);
}

extern "C" void distimgui_call_push_str(distimgui_call* call, const char* value)
{
    Push(call, DISTIMGUI_ARG_STR, const_cast<char*>(value), 0, 0);
}

extern "C" void distimgui_call_push_buf(distimgui_call* call, char* buffer, uint32_t capacity)
{
    Push(call, DISTIMGUI_ARG_BUF, buffer, 0, capacity);
}

extern "C" void distimgui_call_push_vec2(distimgui_call* call, float* xy)
{
    Push(call, DISTIMGUI_ARG_VEC2, xy, 2, 0);
}

extern "C" void distimgui_call_push_vec4(distimgui_call* call, float* xyzw)
{
    Push(call, DISTIMGUI_ARG_VEC4, xyzw, 4, 0);
}

extern "C" void distimgui_call_push_floats(distimgui_call* call, float* values, uint32_t count)
{
    Push(call, DISTIMGUI_ARG_FLOATS, values, count, 0);
}

extern "C" void distimgui_call_push_doubles(distimgui_call* call, double* values, uint32_t count)
{
    Push(call, DISTIMGUI_ARG_DOUBLES, values, count, 0);
}

extern "C" void distimgui_call_push_ints(distimgui_call* call, int* values, uint32_t count)
{
    Push(call, DISTIMGUI_ARG_INTS, values, count, 0);
}

extern "C" void distimgui_call_push_ptr(distimgui_call* call, void* value)
{
    Push(call, DISTIMGUI_ARG_PTR, value, 0, 0);
}

extern "C" int distimgui_call_exec(distimgui_call* call, int* result)
{
    if (call == nullptr)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }
    if (g_dispatch == nullptr)
    {
        SetError(call, DISTIMGUI_CALL_NO_BACKEND);
        return DISTIMGUI_CALL_NO_BACKEND;
    }
    const int code = g_dispatch(call->module, call->function, call->args.data(), static_cast<uint32_t>(call->args.size()), result);
    SetError(call, code);
    return code;
}

extern "C" void distimgui_call_reset(distimgui_call* call)
{
    if (call != nullptr)
    {
        call->args.clear();
        call->error[0] = '\0';
    }
}

extern "C" void distimgui_call_end(distimgui_call* call)
{
    delete call;
}

extern "C" const char* distimgui_call_error(const distimgui_call* call)
{
    return call != nullptr ? call->error : "no call";
}

extern "C" int distimgui_call_describe(const char* module, const char* function, distimgui_signature* out)
{
    if (out == nullptr)
    {
        return DISTIMGUI_CALL_UNKNOWN_FUNCTION;
    }
    if (g_describe == nullptr)
    {
        return DISTIMGUI_CALL_NO_BACKEND;
    }
    return g_describe(module != nullptr ? module : "imgui", function, out);
}
