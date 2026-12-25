#pragma once

/**
 * Host-side C++ helper for calling plugins through the broker process (ADR 0018, doc/16 section 9).
 *
 * When a plugin runs in distimgui_broker.exe the host can call it without the plugin's own header:
 * a call is addressed by (module, function) and a list of typed arguments. This header turns the
 * raw distimgui_broker_call() + distimgui_arg[] sequence into a small fluent API:
 *
 *     #include "sdk/distimgui_broker_client.hpp"
 *     using distimgui::broker::Session;
 *
 *     Session session = Session::start_widget("distimgui_broker.exe", "plugin.dll", &caps, &reason);
 *     if (!session) { ... reason ... }
 *
 *     // in a host frame:
 *     auto call = session.call("acme", "Gauge", "gauge", value, size, color);
 *     if (call.exec() == 0) { int clicked = call.result(); }
 *
 *     int counter = 41;
 *     auto bump = session.call("acme", "Bump", counter);  // counter is an in/out argument
 *     bump.exec();                                        // counter == 42, bump.result() == 2
 *
 * The header is C++17 (inline variables, string_view, fold expressions, guaranteed copy elision)
 * and uses C++20 features when compiled as C++20 (std::span argument overloads and a concept for
 * the variadic Session::call()). It depends only on host/distimgui_broker.h and
 * tunnel/distimgui_tunnel.h; no plugin header, no Dear ImGui header, no extra library.
 *
 * Argument kinds transported by the broker (see distimgui_broker_arg): INT, BOOL, FLOAT, DOUBLE,
 * STR (up to 127 bytes), VEC2, VEC4 and FLOATS (up to 4 values). Strings are copied by value and
 * are not written back; scalar/vector arguments passed as non-const lvalues are written back after
 * a successful call. BUF/INTS/DOUBLES arguments are not part of the broker CALL wire format.
 */

#include "host/distimgui_broker.h"
#include "host/distimgui_broker_protocol.h"
#include "tunnel/distimgui_tunnel.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#if __cplusplus >= 202002L
#include <span>
#include <version>
#endif

#if __cplusplus >= 202002L && defined(__cpp_concepts) && __cpp_concepts >= 201907L
#define DISTIMGUI_BROKER_HELPER_HAS_CONCEPTS 1
#else
#define DISTIMGUI_BROKER_HELPER_HAS_CONCEPTS 0
#endif

#if __cplusplus >= 202002L && defined(__cpp_lib_span) && __cpp_lib_span >= 202002L
#define DISTIMGUI_BROKER_HELPER_HAS_SPAN 1
#else
#define DISTIMGUI_BROKER_HELPER_HAS_SPAN 0
#endif

namespace distimgui
{
namespace broker
{
/** Human-readable description of a broker call status (0, DISTIMGUI_BROKER_STATUS_*, DISTIMGUI_CALL_*). */
inline const char* describe_status(std::int32_t status) noexcept
{
    switch (status)
    {
        case 0:
            return "ok";
        case DISTIMGUI_BROKER_STATUS_DEAD:
            return "broker process is dead";
        case DISTIMGUI_BROKER_STATUS_TIMEOUT:
            return "broker call timed out";
        case -1:
            return "invalid call (null broker or name, too many arguments or argument too large)";
        case DISTIMGUI_CALL_NO_BACKEND:
            return "no tunnel backend";
        case DISTIMGUI_CALL_UNKNOWN_FUNCTION:
            return "unknown function or invalid handle";
        case DISTIMGUI_CALL_TOO_FEW_ARGS:
            return "too few arguments";
        case DISTIMGUI_CALL_TOO_MANY_ARGS:
            return "too many arguments";
        case DISTIMGUI_CALL_KIND_MISMATCH:
            return "argument kind or value mismatch";
        default:
            return "unknown status";
    }
}

/**
 * One call to a plugin widget in the broker process.
 *
 * The object owns the argument staging area; argument pointers are either the caller's variables
 * (non-const lvalue arguments, written back on success) or addresses inside the staging area.
 * Call exec() once (or more times) to perform the call; the object stays valid until destruction.
 */
class Call
{
public:
    static constexpr std::size_t max_args = DISTIMGUI_BROKER_MAX_ARGS;
    static constexpr std::size_t max_text_bytes = 127; /* distimgui_broker_arg::u.s[128] */
    static constexpr std::size_t max_floats = 4;       /* because the inline payload holds 4 floats */

    Call(distimgui_broker* broker, std::string_view module, std::string_view function)
        : broker_(broker)
        , module_(module)
        , function_(function)
        , slots_(std::make_unique<Slot[]>(max_args))
        , args_{}
    {
        valid_ = broker_ != nullptr && !module_.empty() && !function_.empty();
    }

    Call(const Call&) = delete;
    Call& operator=(const Call&) = delete;

    Call(Call&& other) noexcept
        : broker_(other.broker_)
        , module_(std::move(other.module_))
        , function_(std::move(other.function_))
        , slots_(std::move(other.slots_))
        , args_(other.args_)
        , count_(other.count_)
        , valid_(other.valid_)
        , status_(other.status_)
        , result_(other.result_)
    {
        other.broker_ = nullptr;
        other.valid_ = false;
        other.count_ = 0;
    }

    Call& operator=(Call&& other) noexcept
    {
        if (this != &other)
        {
            broker_ = other.broker_;
            module_ = std::move(other.module_);
            function_ = std::move(other.function_);
            slots_ = std::move(other.slots_);
            args_ = other.args_;
            count_ = other.count_;
            valid_ = other.valid_;
            status_ = other.status_;
            result_ = other.result_;
            other.broker_ = nullptr;
            other.valid_ = false;
            other.count_ = 0;
        }
        return *this;
    }

    /** True while the call can be executed (broker and names present, arguments within limits). */
    bool valid() const noexcept
    {
        return valid_;
    }

    std::size_t arg_count() const noexcept
    {
        return count_;
    }

    /* ------------------------------------------------------------------ arguments */

    /** INT: a non-const lvalue is passed as an in/out pointer and written back on success. */
    Call& arg(std::int32_t& value)
    {
        return Push(DISTIMGUI_ARG_INT, &value);
    }

    /** INT by value (rvalues and const lvalues are copied into the call). */
    Call& arg(const std::int32_t& value)
    {
        Slot* slot = Reserve();
        if (slot == nullptr)
        {
            return *this;
        }
        slot->integer = value;
        return Push(DISTIMGUI_ARG_INT, &slot->integer);
    }

    /** BOOL (0/1) by value. */
    Call& arg(const bool& value)
    {
        Slot* slot = Reserve();
        if (slot == nullptr)
        {
            return *this;
        }
        slot->integer = value ? 1 : 0;
        return Push(DISTIMGUI_ARG_BOOL, &slot->integer);
    }

    /** BOOL (0/1) as an in/out pointer; the bool is refreshed before the call and written back on success. */
    Call& arg(bool& value)
    {
        Slot* slot = Reserve();
        if (slot == nullptr)
        {
            return *this;
        }
        slot->integer = value ? 1 : 0;
        slot->bool_output = &value;
        return Push(DISTIMGUI_ARG_BOOL, &slot->integer);
    }

    /** FLOAT: a non-const lvalue is passed as an in/out pointer and written back on success. */
    Call& arg(float& value)
    {
        return Push(DISTIMGUI_ARG_FLOAT, &value);
    }

    /** FLOAT by value. */
    Call& arg(const float& value)
    {
        Slot* slot = Reserve();
        if (slot == nullptr)
        {
            return *this;
        }
        slot->real = value;
        return Push(DISTIMGUI_ARG_FLOAT, &slot->real);
    }

    /** DOUBLE: a non-const lvalue is passed as an in/out pointer and written back on success. */
    Call& arg(double& value)
    {
        return Push(DISTIMGUI_ARG_DOUBLE, &value);
    }

    /** DOUBLE by value. */
    Call& arg(const double& value)
    {
        Slot* slot = Reserve();
        if (slot == nullptr)
        {
            return *this;
        }
        slot->number = value;
        return Push(DISTIMGUI_ARG_DOUBLE, &slot->number);
    }

    /** STR: copied into the staging area (the broker truncates/limits strings to 127 bytes). */
    Call& arg(const char* text)
    {
        return arg(text != nullptr ? std::string_view(text) : std::string_view());
    }

    Call& arg(std::string_view text)
    {
        if (text.size() > max_text_bytes)
        {
            valid_ = false;
            return *this;
        }
        Slot* slot = Reserve();
        if (slot == nullptr)
        {
            return *this;
        }
        slot->text.clear();
        if (!text.empty())
        {
            slot->text.append(text.data(), text.size());
        }
        return Push(DISTIMGUI_ARG_STR, slot->text.data());
    }

    /** VEC2 by value. */
    Call& vec2(float x, float y)
    {
        Slot* slot = Reserve();
        if (slot == nullptr)
        {
            return *this;
        }
        slot->vector[0] = x;
        slot->vector[1] = y;
        return Push(DISTIMGUI_ARG_VEC2, slot->vector, 2);
    }

    /** VEC2 in/out: a non-const array is filled by the plugin on success. */
    Call& vec2(float (&xy)[2])
    {
        return Push(DISTIMGUI_ARG_VEC2, xy, 2);
    }

    /** VEC2 by value from a const array. */
    Call& vec2(const float (&xy)[2])
    {
        return vec2(xy[0], xy[1]);
    }

    /** VEC4 by value. */
    Call& vec4(float x, float y, float z, float w)
    {
        Slot* slot = Reserve();
        if (slot == nullptr)
        {
            return *this;
        }
        slot->vector[0] = x;
        slot->vector[1] = y;
        slot->vector[2] = z;
        slot->vector[3] = w;
        return Push(DISTIMGUI_ARG_VEC4, slot->vector, 4);
    }

    /** VEC4 in/out: a non-const array is filled by the plugin on success. */
    Call& vec4(float (&xyzw)[4])
    {
        return Push(DISTIMGUI_ARG_VEC4, xyzw, 4);
    }

    /** VEC4 by value from a const array. */
    Call& vec4(const float (&xyzw)[4])
    {
        return vec4(xyzw[0], xyzw[1], xyzw[2], xyzw[3]);
    }

    /** FLOATS by value (1 to 4 values; the broker payload has four inline floats). */
    Call& floats(const float* values, std::size_t count)
    {
        if (count > max_floats)
        {
            valid_ = false;
            return *this;
        }
        Slot* slot = Reserve();
        if (slot == nullptr)
        {
            return *this;
        }
        for (std::size_t i = 0; i < count; i++)
        {
            slot->vector[i] = values != nullptr ? values[i] : 0.0f;
        }
        return Push(DISTIMGUI_ARG_FLOATS, slot->vector, static_cast<std::uint32_t>(count));
    }

    /** FLOATS in/out: a non-const array is written back by the plugin on success (up to 4 values). */
    Call& floats(float* values, std::size_t count)
    {
        if (count > max_floats)
        {
            valid_ = false;
            return *this;
        }
        return Push(DISTIMGUI_ARG_FLOATS, values, static_cast<std::uint32_t>(count));
    }

    Call& floats(std::initializer_list<float> values)
    {
        return floats(values.begin(), values.size());
    }

    Call& arg(float (&xy)[2])
    {
        return vec2(xy);
    }

    Call& arg(const float (&xy)[2])
    {
        return vec2(xy);
    }

    Call& arg(float (&xyzw)[4])
    {
        return vec4(xyzw);
    }

    Call& arg(const float (&xyzw)[4])
    {
        return vec4(xyzw);
    }

    /** Escape hatch for a raw argument (the value pointer stays the caller's responsibility). */
    Call& raw(const distimgui_arg& argument)
    {
        if (!valid_)
        {
            return *this;
        }
        if (count_ >= max_args)
        {
            valid_ = false;
            return *this;
        }
        args_[count_++] = argument;
        return *this;
    }

#if DISTIMGUI_BROKER_HELPER_HAS_SPAN
    /** C++20: FLOATS from a span (1 to 4 values). */
    Call& arg(std::span<const float> values)
    {
        return floats(values.data(), values.size());
    }

    /** C++20: VEC2 from a span of two floats. */
    Call& vec2(std::span<const float, 2> xy)
    {
        return vec2(xy[0], xy[1]);
    }

    /** C++20: VEC4 from a span of four floats. */
    Call& vec4(std::span<const float, 4> xyzw)
    {
        return vec4(xyzw[0], xyzw[1], xyzw[2], xyzw[3]);
    }
#endif

    /* ------------------------------------------------------------------ execution */

    /** Executes the call through the broker; returns the status (0 on success, see describe_status). */
    std::int32_t exec()
    {
        status_ = -1;
        result_ = 0;
        if (!valid_)
        {
            return status_;
        }
        for (std::size_t i = 0; i < count_; i++)
        {
            if (args_[i].kind == DISTIMGUI_ARG_BOOL && slots_[i].bool_output != nullptr)
            {
                slots_[i].integer = *slots_[i].bool_output ? 1 : 0;
            }
        }
        status_ = distimgui_broker_call(broker_, module_.c_str(), function_.c_str(), args_.data(), static_cast<std::uint32_t>(count_), &result_);
        if (status_ == 0)
        {
            for (std::size_t i = 0; i < count_; i++)
            {
                if (args_[i].kind == DISTIMGUI_ARG_BOOL && slots_[i].bool_output != nullptr)
                {
                    *slots_[i].bool_output = slots_[i].integer != 0;
                }
            }
        }
        return status_;
    }

    /** True when the last exec() succeeded (status 0). */
    bool ok() const noexcept
    {
        return status_ == 0;
    }

    /** Status of the last exec() (-1 before it runs). */
    std::int32_t status() const noexcept
    {
        return status_;
    }

    /** Widget result of the last exec() (the int returned by the plugin; 0 when not available). */
    std::int32_t result() const noexcept
    {
        return result_;
    }

    /** Description of the last exec() status. */
    const char* status_text() const noexcept
    {
        return describe_status(status_);
    }

    /** Alias for status_text(), matching distimgui::client::Call::error(). */
    const char* error() const noexcept
    {
        return status_text();
    }

private:
    struct Slot
    {
        std::int32_t integer = 0;
        float real = 0.0f;
        double number = 0.0;
        float vector[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        std::string text;
        bool* bool_output = nullptr;
    };

    Slot* Reserve()
    {
        if (!valid_)
        {
            return nullptr;
        }
        if (count_ >= max_args)
        {
            valid_ = false;
            return nullptr;
        }
        return &slots_[count_];
    }

    Call& Push(std::uint32_t kind, void* value, std::uint32_t count = 0)
    {
        if (!valid_)
        {
            return *this;
        }
        if (count_ >= max_args)
        {
            valid_ = false;
            return *this;
        }
        distimgui_arg& target = args_[count_];
        target.kind = kind;
        target.count = count;
        target.value = value;
        target.capacity = 0;
        target.reserved = 0;
        count_++;
        return *this;
    }

    distimgui_broker* broker_ = nullptr;
    std::string module_;
    std::string function_;
    std::unique_ptr<Slot[]> slots_;
    std::array<distimgui_arg, max_args> args_;
    std::size_t count_ = 0;
    bool valid_ = false;
    std::int32_t status_ = -1;
    std::int32_t result_ = 0;
};

#if DISTIMGUI_BROKER_HELPER_HAS_CONCEPTS
/** C++20 concept: a value that Call accepts in one of its arg()/vec*()/floats() overloads. */
template <class T>
concept BrokerArg = requires(Call& call, T&& value) { call.arg(std::forward<T>(value)); };
#endif

/**
 * Owns a broker process and creates Call objects for it (RAII around distimgui_broker_start/stop).
 * A call created by Session::call() runs on the session's broker; the Session may be moved, but
 * the broker handle must stay alive until all Call objects are executed.
 */
class Session
{
public:
    Session() noexcept = default;

    ~Session()
    {
        reset();
    }

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    Session(Session&& other) noexcept
        : broker_(other.broker_)
    {
        other.broker_ = nullptr;
    }

    Session& operator=(Session&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            broker_ = other.broker_;
            other.broker_ = nullptr;
        }
        return *this;
    }

    /** Starts the broker with a widget plugin (as distimgui_broker_start). */
    static Session
    start_widget(const char* broker_exe, const char* plugin_path, const distimgui_render_caps* caps = nullptr, const char** reason = nullptr)
    {
        Session session;
        session.broker_ = distimgui_broker_start(broker_exe, plugin_path, caps, reason);
        return session;
    }

    /** Starts the broker with a display plugin (as distimgui_broker_start_display). */
    static Session start_display(const char* broker_exe,
                                 const char* display_plugin,
                                 const distimgui_render_caps* caps,
                                 std::int32_t width,
                                 std::int32_t height,
                                 const char* title,
                                 bool visible,
                                 const char** reason = nullptr)
    {
        Session session;
        session.broker_ = distimgui_broker_start_display(broker_exe, display_plugin, caps, width, height, title, visible ? 1 : 0, reason);
        return session;
    }

    /** Takes ownership of an existing raw broker handle. */
    static Session adopt(distimgui_broker* broker) noexcept
    {
        Session session;
        session.broker_ = broker;
        return session;
    }

    bool valid() const noexcept
    {
        return broker_ != nullptr;
    }

    explicit operator bool() const noexcept
    {
        return valid();
    }

    distimgui_broker* raw() const noexcept
    {
        return broker_;
    }

    /** Stops the broker process (if any) and releases the handle. */
    void reset() noexcept
    {
        if (broker_ != nullptr)
        {
            distimgui_broker_stop(broker_);
            broker_ = nullptr;
        }
    }

    std::uint32_t process_id() const noexcept
    {
        return distimgui_broker_process_id(broker_);
    }

    bool alive() const noexcept
    {
        return broker_ != nullptr && distimgui_broker_alive(broker_) != 0;
    }

    /** Restarts the broker process and initialises the plugin again; returns true on success. */
    bool restart() noexcept
    {
        return broker_ != nullptr && distimgui_broker_restart(broker_) == 0;
    }

    /** Display mode: pumps the display events; returns 1 when the window should close (as the C API). */
    std::int32_t begin_frame() const noexcept
    {
        return broker_ != nullptr ? distimgui_broker_begin_frame(broker_) : -1;
    }

    /** Display mode: presents the current host frame in the broker's display (as the C API). */
    std::int32_t present() const noexcept
    {
        return broker_ != nullptr ? distimgui_broker_present(broker_) : -1;
    }

    /**
     * Starts a call to (module, function) with optional leading arguments:
     *
     *     auto call = session.call("acme", "Gauge", "gauge", value, size, color);
     *
     * Non-const lvalue scalar/array arguments are passed as in/out pointers; everything else is
     * staged by value. Additional arguments can be appended with Call::arg()/vec2()/vec4().
     */
    template <class... Args>
    Call call(std::string_view module, std::string_view function, Args&&... args) const
#if DISTIMGUI_BROKER_HELPER_HAS_CONCEPTS
        requires(BrokerArg<Args> && ...)
#endif
    {
        Call result(broker_, module, function);
        (result.arg(std::forward<Args>(args)), ...);
        return result;
    }

private:
    distimgui_broker* broker_ = nullptr;
};
}  // namespace broker
}  // namespace distimgui

#undef DISTIMGUI_BROKER_HELPER_HAS_CONCEPTS
#undef DISTIMGUI_BROKER_HELPER_HAS_SPAN
