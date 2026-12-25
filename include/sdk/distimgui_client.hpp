#pragma once

/**
 * Host-side C++ helper for calling widgets through the tunnel (ADR 0012, ADR 0018).
 *
 * Header-only, C++11. It wraps distimgui_call_* into a small fluent object so a host can call a
 * plugin widget by name without writing push/exec/end by hand:
 *
 *     distimgui::client::Call call("acme", "Gauge");
 *     call.str("load").f(&load).v2(size).v4(color);
 *     int clicked = 0;
 *     if (call.exec(&clicked) != DISTIMGUI_CALL_OK) { ... call.error() ... }
 *
 * The object owns nothing but the tunnel call handle; argument pointers are the caller's variables
 * and stay valid until exec() returns.
 */

#include "tunnel/distimgui_tunnel.h"

#include <cstddef>

namespace distimgui
{
namespace client
{
class Call
{
public:
    Call(const char* module, const char* function)
        : call_(distimgui_call_begin(module, function))
    {
    }
    ~Call()
    {
        if (call_ != nullptr)
        {
            distimgui_call_end(call_);
        }
    }

    Call(const Call&) = delete;
    Call& operator=(const Call&) = delete;

    bool valid() const
    {
        return call_ != nullptr;
    }

    Call& i(int* value)
    {
        distimgui_call_push_int(call_, value);
        return *this;
    }
    Call& f(float* value)
    {
        distimgui_call_push_float(call_, value);
        return *this;
    }
    Call& d(double* value)
    {
        distimgui_call_push_double(call_, value);
        return *this;
    }
    Call& b(int* value)
    {
        distimgui_call_push_bool(call_, value);
        return *this;
    }
    Call& str(const char* value)
    {
        distimgui_call_push_str(call_, value);
        return *this;
    }
    Call& buf(char* buffer, uint32_t capacity)
    {
        distimgui_call_push_buf(call_, buffer, capacity);
        return *this;
    }
    Call& v2(float* xy)
    {
        distimgui_call_push_vec2(call_, xy);
        return *this;
    }
    Call& v4(float* xyzw)
    {
        distimgui_call_push_vec4(call_, xyzw);
        return *this;
    }
    Call& floats(float* values, uint32_t count)
    {
        distimgui_call_push_floats(call_, values, count);
        return *this;
    }
    Call& doubles(double* values, uint32_t count)
    {
        distimgui_call_push_doubles(call_, values, count);
        return *this;
    }
    Call& ints(int* values, uint32_t count)
    {
        distimgui_call_push_ints(call_, values, count);
        return *this;
    }
    Call& ptr(void* value)
    {
        distimgui_call_push_ptr(call_, value);
        return *this;
    }

    /* Dispatches the call; returns DISTIMGUI_CALL_* and writes the widget result to *result when
     * result is not null. */
    int exec(int* result = nullptr)
    {
        return distimgui_call_exec(call_, result);
    }

    const char* error() const
    {
        return distimgui_call_error(call_);
    }

    /* Reflection without calling: returns DISTIMGUI_CALL_OK and fills signature, or an error. */
    static int describe(const char* module, const char* function, distimgui_signature* out)
    {
        return distimgui_call_describe(module, function, out);
    }

private:
    distimgui_call* call_;
};
}  // namespace client
}  // namespace distimgui
