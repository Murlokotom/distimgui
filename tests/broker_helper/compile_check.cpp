// Compile-only check: include/sdk/distimgui_broker_client.hpp must work as C++17 as well as C++20
// (the main broker_helper_test target exercises the C++20 std::span overloads).

#include "sdk/distimgui_broker_client.hpp"

#include <cstdint>
#include <string>

namespace
{
[[maybe_unused]] void UseBrokerHelper(distimgui_broker* broker)
{
    distimgui::broker::Session session = distimgui::broker::Session::adopt(broker);
    if (!session.valid())
    {
        return;
    }
    std::int32_t counter = 41;
    float value = 0.5f;
    float size[2] = {10.0f, 20.0f};
    float color[4] = {1.0f, 0.5f, 0.25f, 1.0f};
    bool flag = false;

    auto call = session.call("acme", "Gauge", "gauge", value, size, color);
    call.arg(counter).arg(flag).arg(3.5).arg(2.0f).arg(true);
    call.vec2(1.0f, 2.0f).vec4(1.0f, 0.0f, 0.0f, 1.0f).floats({1.0f, 2.0f, 3.0f, 4.0f});
    const float values[3] = {1.0f, 2.0f, 3.0f};
    call.floats(values, 3);
    call.arg(std::string("text"));
    call.arg(std::string_view("view"));
    const std::int32_t status = call.exec();
    (void)status;
    (void)call.ok();
    (void)call.result();
    (void)call.status_text();
    (void)call.error();
    (void)session.process_id();
    (void)session.alive();
    (void)session.restart();
    (void)session.begin_frame();
    (void)session.present();
    session.reset();
}
}  // namespace
