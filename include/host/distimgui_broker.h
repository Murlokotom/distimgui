#pragma once

/**
 * Host client of the plugin broker process (ADR 0018, doc/16 section 9, stage E-1).
 *
 * The broker runs an isolated widget plugin in its own process. A call is addressed by (module,
 * function) and serialized through shared memory; the broker answers with drawing commands, which
 * this client replays into the host's current window through the host services. Every host-service
 * call the plugin makes that needs Dear ImGui state (cursor, invisible button, text metrics, colour,
 * textures) is an interaction round trip executed here while the call is in flight.
 *
 * Windows only (named shared memory + events). Not packaged yet.
 */

#include "dist/distimgui_render_caps.h"
#include "tunnel/distimgui_tunnel.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct distimgui_broker distimgui_broker;

    /* Starts `broker_exe` with `plugin_path`, sends the host capabilities and initialises the
     * plugin. Returns NULL on failure; *reason (when not null) explains why. */
    distimgui_broker* distimgui_broker_start(const char* broker_exe, const char* plugin_path, const distimgui_render_caps* caps, const char** reason);
    void distimgui_broker_stop(distimgui_broker* broker);

    /* Calls a widget of the plugin by name. Runs inside an open Dear ImGui window: interaction
     * queries are answered against the host's current state and the returned drawing commands are
     * replayed into the current window. Returns the call status (0 = ok). */
    int32_t
    distimgui_broker_call(distimgui_broker* broker, const char* module, const char* function, distimgui_arg* args, uint32_t count, int32_t* result);

    /* OS process id of the broker, 0 when not running. */
    uint32_t distimgui_broker_process_id(const distimgui_broker* broker);

    /* Transport-level status returned by distimgui_broker_call when the broker died (or stalled):
     * the plugin is gone, the host keeps running. */
#define DISTIMGUI_BROKER_STATUS_DEAD (-3)
#define DISTIMGUI_BROKER_STATUS_TIMEOUT (-2)

    /* 1 while the broker process is alive, 0 once it exited or was killed. */
    int32_t distimgui_broker_alive(const distimgui_broker* broker);
    /* Replaces a dead (or live) broker with a fresh process and initialises the plugin again.
     * Returns 0 on success; on failure the broker stays dead. */
    int32_t distimgui_broker_restart(distimgui_broker* broker);

    /* Transport-level status returned by distimgui_broker_call when the broker died (or stalled):
     * the plugin is gone, the host keeps running. */
#define DISTIMGUI_BROKER_STATUS_DEAD (-3)
#define DISTIMGUI_BROKER_STATUS_TIMEOUT (-2)

    /* 1 while the broker process is alive, 0 once it exited or was killed. */
    int32_t distimgui_broker_alive(const distimgui_broker* broker);
    /* Replaces a dead (or live) broker with a fresh process and initialises the plugin again.
     * Returns 0 on success; on failure the broker stays dead. */
    int32_t distimgui_broker_restart(distimgui_broker* broker);

    /* --- E-2: display plugins over IPC --- */

    /* Starts a broker that hosts an isolated display plugin (window + input + renderer). */
    distimgui_broker* distimgui_broker_start_display(const char* broker_exe,
                                                     const char* display_plugin,
                                                     const distimgui_render_caps* caps,
                                                     int32_t width,
                                                     int32_t height,
                                                     const char* title,
                                                     int32_t visible,
                                                     const char** reason);
    /* Pumps the display's events through the broker, applies the input it collected to the host's
     * Dear ImGui (mouse, keys, text, display size and scale). Returns 1 when the window should close. */
    int32_t distimgui_broker_begin_frame(distimgui_broker* broker);
    /* Serializes the host's current frame (ImGui::Render() output and texture updates) into the
     * shared block, has the broker present it and marks the textures processed. Returns 0 on success. */
    int32_t distimgui_broker_present(distimgui_broker* broker);

#ifdef __cplusplus
}
#endif
