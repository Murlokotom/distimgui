#pragma once

/**
 * Wire format between the host and the plugin broker process (ADR 0018, doc/16 section 9, stage E-1).
 *
 * One shared-memory block and two named events carry a synchronous request/reply exchange:
 * host writes a message and signals `req`; the broker reads it and signals `rep`. During a plugin
 * call the broker may send INTERACT requests (the plugin's host-service calls that need Dear ImGui:
 * cursor position, invisible button, text metrics, colour, textures); the host answers each one
 * with INTERACT_REPLY on the same channel. Everything is fixed-size POD with offsets, no pointers.
 */

#include "dist/distimgui_render_caps.h"
#include "host/distimgui_draw_data.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define DISTIMGUI_BROKER_MAGIC 0x44494250u /* "DIBP" */
#define DISTIMGUI_BROKER_VERSION 3u
#define DISTIMGUI_BROKER_SHM_SIZE (8u * 1024u * 1024u)

#define DISTIMGUI_BROKER_MSG_INIT 1u
#define DISTIMGUI_BROKER_MSG_CALL 2u
#define DISTIMGUI_BROKER_MSG_INTERACT 3u
#define DISTIMGUI_BROKER_MSG_INTERACT_REPLY 4u
#define DISTIMGUI_BROKER_MSG_RESPONSE 5u
#define DISTIMGUI_BROKER_MSG_QUIT 6u
#define DISTIMGUI_BROKER_MSG_READY 7u
#define DISTIMGUI_BROKER_MSG_FRAME_BEGIN 8u
#define DISTIMGUI_BROKER_MSG_FRAME_PRESENT 9u
#define DISTIMGUI_BROKER_MSG_UI_CALL 10u
#define DISTIMGUI_BROKER_MSG_UI_REPLY 11u

/* Mode of the broker: a widget plugin (E-1) or a display plugin (E-2). */
#define DISTIMGUI_BROKER_MODE_WIDGET 0u
#define DISTIMGUI_BROKER_MODE_DISPLAY 1u

/* Second shared block: one serialized frame (host -> broker), offsets instead of pointers. */
#define DISTIMGUI_BROKER_FRAME_BLOCK_SIZE (8u * 1024u * 1024u)
#define DISTIMGUI_BROKER_FRAME_MAGIC 0x44494652u /* "DIFR" */

    typedef struct distimgui_broker_frame_header
    {
        uint32_t magic;
        uint32_t version;
        uint32_t list_count;
        uint32_t list_offset;
        uint32_t texture_count;
        uint32_t texture_offset;
        uint32_t total_size;
        float display_pos[2];
        float display_size[2];
        float framebuffer_scale[2];
    } distimgui_broker_frame_header;

    typedef struct distimgui_broker_frame_list
    {
        uint32_t vertex_count;
        uint32_t vertex_offset;
        uint32_t index_count;
        uint32_t index_offset;
        uint32_t index_size;
        uint32_t cmd_count;
        uint32_t cmd_offset;
    } distimgui_broker_frame_list;

    typedef struct distimgui_broker_frame_texture
    {
        uint32_t status;
        uint32_t format;
        uint32_t width;
        uint32_t height;
        uint32_t pixels_size;
        uint32_t pixels_offset;
        uint64_t key;
    } distimgui_broker_frame_texture;

    /* Input collected by the display plugin during begin_frame, returned to the host. */
    typedef struct distimgui_broker_key_event
    {
        int32_t key;
        int32_t down;
    } distimgui_broker_key_event;

#define DISTIMGUI_BROKER_MAX_KEYS 16u
#define DISTIMGUI_BROKER_MAX_CHARS 128u

    typedef struct distimgui_broker_inputs
    {
        int32_t close_requested;
        float display_size[2];
        float framebuffer_scale[2];
        float mouse_x;
        float mouse_y;
        int32_t has_mouse;
        int32_t mouse_buttons[3];
        float wheel_x;
        float wheel_y;
        uint32_t char_count;
        char chars[DISTIMGUI_BROKER_MAX_CHARS];
        uint32_t key_count;
        distimgui_broker_key_event keys[DISTIMGUI_BROKER_MAX_KEYS];
    } distimgui_broker_inputs;

    typedef struct distimgui_broker_header
    {
        uint32_t magic;
        uint32_t version;
        uint32_t type;
        uint32_t seq;
        int32_t status;
        uint32_t size;
    } distimgui_broker_header;

    /* Argument value carried by value; strings are copied into the record. */
    typedef struct distimgui_broker_arg
    {
        uint32_t kind;  /* distimgui_arg_kind */
        uint32_t count; /* array length, for FLOATS/DOUBLES/INTS up to 4 values inline */
        union
        {
            int64_t i;
            double d;
            float v[4];
            char s[128];
        } u;
    } distimgui_broker_arg;

#define DISTIMGUI_BROKER_MAX_ARGS 16u

    typedef struct distimgui_broker_call_request
    {
        char module[32];
        char function[48];
        uint32_t arg_count;
        distimgui_broker_arg args[DISTIMGUI_BROKER_MAX_ARGS];
    } distimgui_broker_call_request;

    /* Host-service calls the plugin makes that need the host's Dear ImGui state. */
#define DISTIMGUI_BROKER_OP_CURSOR_POS 1u
#define DISTIMGUI_BROKER_OP_INVISIBLE_BUTTON 2u
#define DISTIMGUI_BROKER_OP_CALC_TEXT_SIZE 3u
#define DISTIMGUI_BROKER_OP_COLOR_U32 4u
#define DISTIMGUI_BROKER_OP_TEXTURE_CREATE 5u
#define DISTIMGUI_BROKER_OP_TEXTURE_DESTROY 6u
#define DISTIMGUI_BROKER_OP_GET_FRAME_HEIGHT 7u
#define DISTIMGUI_BROKER_OP_IS_ITEM_HOVERED 8u
#define DISTIMGUI_BROKER_OP_IS_ITEM_ACTIVE 9u
#define DISTIMGUI_BROKER_OP_CONTENT_AVAIL 10u
#define DISTIMGUI_BROKER_OP_DUMMY 11u
#define DISTIMGUI_BROKER_OP_PUSH_CLIP_RECT 12u
#define DISTIMGUI_BROKER_OP_POP_CLIP_RECT 13u
#define DISTIMGUI_BROKER_OP_TEXTURE_UPDATE 14u
#define DISTIMGUI_BROKER_OP_KEY_FROM_NAME 15u
#define DISTIMGUI_BROKER_OP_GET_CLIPBOARD 16u
#define DISTIMGUI_BROKER_OP_SET_CLIPBOARD 17u

    typedef struct distimgui_broker_interact
    {
        uint32_t op;
        float f[8];
        int32_t i[4];
        uint64_t u;
        uint32_t data_size;
        char text[128];
        uint8_t data[1024]; /* small inline payload; larger texture pixels follow the struct (aligned) in the shared block */
    } distimgui_broker_interact;

    typedef struct distimgui_broker_interact_reply
    {
        int32_t i[4];
        float f[4];
        uint64_t u;
        char text[512];
    } distimgui_broker_interact_reply;

    /* Drawing commands the broker collected during a call; replayed by the host in order. */
#define DISTIMGUI_BROKER_CMD_RECT_FILLED 1u
#define DISTIMGUI_BROKER_CMD_RECT_FILLED_MULTI 2u
#define DISTIMGUI_BROKER_CMD_RECT 3u
#define DISTIMGUI_BROKER_CMD_LINE 4u
#define DISTIMGUI_BROKER_CMD_CIRCLE_FILLED 5u
#define DISTIMGUI_BROKER_CMD_TEXT 6u
#define DISTIMGUI_BROKER_CMD_PATH_ARC_TO 7u
#define DISTIMGUI_BROKER_CMD_PATH_STROKE 8u
#define DISTIMGUI_BROKER_CMD_IMAGE 9u

    typedef struct distimgui_broker_command
    {
        uint32_t op;
        float f[8];
        uint32_t col;
        uint32_t col2[4];
        uint64_t texture;
        uint32_t text_len;
        char text[96];
    } distimgui_broker_command;

#define DISTIMGUI_BROKER_MAX_COMMANDS 64u

    typedef struct distimgui_broker_response
    {
        int32_t status; /* 0 = ok, or a DISTIMGUI_CALL_* / plugin status */
        int32_t result;
        uint32_t command_count;
        uint32_t out_arg_count; /* scalar/vector arguments written back by the call (E-3) */
        char reason[128];
        distimgui_broker_arg out_args[DISTIMGUI_BROKER_MAX_ARGS];
        distimgui_broker_command commands[DISTIMGUI_BROKER_MAX_COMMANDS];
    } distimgui_broker_response;

    /* UI tunnel over IPC (host services v5, UI tunnel v3): broker -> host call and reply. The
     * variable-length payload (font bytes, polyline points, style copy) follows the struct at
     * payload.raw + aligned sizeof(struct). */
    typedef struct distimgui_broker_ui_request
    {
        uint32_t op;
        int32_t i[8];
        uint32_t u[4];
        uint64_t u64[4];
        float f[16];
        char text[512];
        char text2[256];
        uint32_t data_size;
    } distimgui_broker_ui_request;

    typedef struct distimgui_broker_ui_reply
    {
        int32_t i[4];
        uint32_t u[4];
        uint64_t u64[2];
        float f[12];
        char text[4096];
        uint32_t text_length;
        uint32_t data_size;
    } distimgui_broker_ui_reply;

    typedef struct distimgui_broker_init
    {
        distimgui_render_caps caps;
        uint32_t mode; /* DISTIMGUI_BROKER_MODE_* */
        int32_t width;
        int32_t height;
        int32_t visible;
        char title[64];
    } distimgui_broker_init;

    typedef struct distimgui_broker_shm
    {
        distimgui_broker_header header;
        union
        {
            uint8_t raw[DISTIMGUI_BROKER_SHM_SIZE - sizeof(distimgui_broker_header)];
            distimgui_broker_init init;
            distimgui_broker_call_request call;
            distimgui_broker_interact interact;
            distimgui_broker_interact_reply reply;
            distimgui_broker_response response;
            distimgui_broker_inputs inputs;
        } payload;
    } distimgui_broker_shm;

#ifdef __cplusplus
}
#endif
