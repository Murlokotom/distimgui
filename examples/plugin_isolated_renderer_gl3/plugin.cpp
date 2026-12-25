// An isolated OpenGL 3 renderer plugin (ADR 0018, doc/16): no Dear ImGui header, no link dependency
// on the host, its own GL function loader and shader. It draws the C mirror of the frame from
// host/distimgui_draw_data.h and is pixel-identical to the in-tree imgui_renderer_gl3.

#include "host/distimgui_renderer_plugin.h"
#include "sdk/distimgui_sdk.hpp"

#if !defined(_WIN32)
#error "the isolated GL3 renderer plugin currently implements the WGL loader"
#endif

#include <windows.h>

#include <GL/gl.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifndef GLAPIENTRY
#define GLAPIENTRY APIENTRY
#endif

typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER 0x8B30
#endif
#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_COMPILE_STATUS
#define GL_COMPILE_STATUS 0x8B81
#endif
#ifndef GL_LINK_STATUS
#define GL_LINK_STATUS 0x8B82
#endif
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#endif
#ifndef GL_ELEMENT_ARRAY_BUFFER
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#endif
#ifndef GL_STREAM_DRAW
#define GL_STREAM_DRAW 0x88E0
#endif
#ifndef GL_FUNC_ADD
#define GL_FUNC_ADD 0x8006
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_TEXTURE_MIN_FILTER
#define GL_TEXTURE_MIN_FILTER 0x2801
#endif
#ifndef GL_TEXTURE_MAG_FILTER
#define GL_TEXTURE_MAG_FILTER 0x2800
#endif
#ifndef GL_TEXTURE_WRAP_S
#define GL_TEXTURE_WRAP_S 0x2802
#endif
#ifndef GL_TEXTURE_WRAP_T
#define GL_TEXTURE_WRAP_T 0x2803
#endif
#ifndef GL_LINEAR
#define GL_LINEAR 0x2601
#endif
#ifndef GL_RGBA8
#define GL_RGBA8 0x8058
#endif
#ifndef GL_RED
#define GL_RED 0x1903
#endif
#ifndef GL_R8
#define GL_R8 0x8229
#endif
#ifndef GL_BLEND
#define GL_BLEND 0x0BE2
#endif
#ifndef GL_SCISSOR_TEST
#define GL_SCISSOR_TEST 0x0C11
#endif
#ifndef GL_CULL_FACE
#define GL_CULL_FACE 0x0B44
#endif
#ifndef GL_DEPTH_TEST
#define GL_DEPTH_TEST 0x0B71
#endif
#ifndef GL_UNPACK_ALIGNMENT
#define GL_UNPACK_ALIGNMENT 0x0CF5
#endif
#ifndef GL_TEXTURE_2D
#define GL_TEXTURE_2D 0x0DE1
#endif

namespace
{
typedef GLuint(GLAPIENTRY* PFN_glCreateShader)(GLenum);
typedef void(GLAPIENTRY* PFN_glShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*);
typedef void(GLAPIENTRY* PFN_glCompileShader)(GLuint);
typedef void(GLAPIENTRY* PFN_glGetShaderiv)(GLuint, GLenum, GLint*);
typedef void(GLAPIENTRY* PFN_glGetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
typedef void(GLAPIENTRY* PFN_glDeleteShader)(GLuint);
typedef GLuint(GLAPIENTRY* PFN_glCreateProgram)(void);
typedef void(GLAPIENTRY* PFN_glAttachShader)(GLuint, GLuint);
typedef void(GLAPIENTRY* PFN_glBindAttribLocation)(GLuint, GLuint, const GLchar*);
typedef void(GLAPIENTRY* PFN_glLinkProgram)(GLuint);
typedef void(GLAPIENTRY* PFN_glGetProgramiv)(GLuint, GLenum, GLint*);
typedef void(GLAPIENTRY* PFN_glDeleteProgram)(GLuint);
typedef void(GLAPIENTRY* PFN_glUseProgram)(GLuint);
typedef GLint(GLAPIENTRY* PFN_glGetUniformLocation)(GLuint, const GLchar*);
typedef void(GLAPIENTRY* PFN_glUniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat*);
typedef void(GLAPIENTRY* PFN_glUniform1i)(GLint, GLint);
typedef void(GLAPIENTRY* PFN_glGenBuffers)(GLsizei, GLuint*);
typedef void(GLAPIENTRY* PFN_glBindBuffer)(GLenum, GLuint);
typedef void(GLAPIENTRY* PFN_glBufferData)(GLenum, GLsizeiptr, const void*, GLenum);
typedef void(GLAPIENTRY* PFN_glDeleteBuffers)(GLsizei, const GLuint*);
typedef void(GLAPIENTRY* PFN_glGenVertexArrays)(GLsizei, GLuint*);
typedef void(GLAPIENTRY* PFN_glBindVertexArray)(GLuint);
typedef void(GLAPIENTRY* PFN_glDeleteVertexArrays)(GLsizei, const GLuint*);
typedef void(GLAPIENTRY* PFN_glEnableVertexAttribArray)(GLuint);
typedef void(GLAPIENTRY* PFN_glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
typedef void(GLAPIENTRY* PFN_glActiveTexture)(GLenum);
typedef void(GLAPIENTRY* PFN_glBlendEquation)(GLenum);
typedef void(GLAPIENTRY* PFN_glBlendFuncSeparate)(GLenum, GLenum, GLenum, GLenum);
typedef void(GLAPIENTRY* PFN_glDrawElementsBaseVertex)(GLenum, GLsizei, GLenum, const void*, GLint);

struct Gl
{
    PFN_glCreateShader CreateShader;
    PFN_glShaderSource ShaderSource;
    PFN_glCompileShader CompileShader;
    PFN_glGetShaderiv GetShaderiv;
    PFN_glGetShaderInfoLog GetShaderInfoLog;
    PFN_glDeleteShader DeleteShader;
    PFN_glCreateProgram CreateProgram;
    PFN_glAttachShader AttachShader;
    PFN_glBindAttribLocation BindAttribLocation;
    PFN_glLinkProgram LinkProgram;
    PFN_glGetProgramiv GetProgramiv;
    PFN_glDeleteProgram DeleteProgram;
    PFN_glUseProgram UseProgram;
    PFN_glGetUniformLocation GetUniformLocation;
    PFN_glUniformMatrix4fv UniformMatrix4fv;
    PFN_glUniform1i Uniform1i;
    PFN_glGenBuffers GenBuffers;
    PFN_glBindBuffer BindBuffer;
    PFN_glBufferData BufferData;
    PFN_glDeleteBuffers DeleteBuffers;
    PFN_glGenVertexArrays GenVertexArrays;
    PFN_glBindVertexArray BindVertexArray;
    PFN_glDeleteVertexArrays DeleteVertexArrays;
    PFN_glEnableVertexAttribArray EnableVertexAttribArray;
    PFN_glVertexAttribPointer VertexAttribPointer;
    PFN_glActiveTexture ActiveTexture;
    PFN_glBlendEquation BlendEquation;
    PFN_glBlendFuncSeparate BlendFuncSeparate;
    PFN_glDrawElementsBaseVertex DrawElementsBaseVertex;
};

void* LoadGlFunction(const char* name)
{
    typedef void*(APIENTRY * wgl_get_fn)(const char*);
    HMODULE opengl = GetModuleHandleA("opengl32.dll");
    wgl_get_fn wgl_get = opengl != nullptr ? reinterpret_cast<wgl_get_fn>(GetProcAddress(opengl, "wglGetProcAddress")) : nullptr;
    void* pointer = wgl_get != nullptr ? wgl_get(name) : nullptr;
    if (pointer == nullptr && opengl != nullptr)
    {
        pointer = reinterpret_cast<void*>(GetProcAddress(opengl, name));
    }
    return pointer;
}

template <typename T> bool Load(Gl& gl, T& field, const char* name)
{
    field = reinterpret_cast<T>(LoadGlFunction(name));
    return field != nullptr;
}

bool LoadGl(Gl& gl)
{
    bool ok = true;
    ok = Load(gl, gl.CreateShader, "glCreateShader") && ok;
    ok = Load(gl, gl.ShaderSource, "glShaderSource") && ok;
    ok = Load(gl, gl.CompileShader, "glCompileShader") && ok;
    ok = Load(gl, gl.GetShaderiv, "glGetShaderiv") && ok;
    ok = Load(gl, gl.GetShaderInfoLog, "glGetShaderInfoLog") && ok;
    ok = Load(gl, gl.DeleteShader, "glDeleteShader") && ok;
    ok = Load(gl, gl.CreateProgram, "glCreateProgram") && ok;
    ok = Load(gl, gl.AttachShader, "glAttachShader") && ok;
    ok = Load(gl, gl.BindAttribLocation, "glBindAttribLocation") && ok;
    ok = Load(gl, gl.LinkProgram, "glLinkProgram") && ok;
    ok = Load(gl, gl.GetProgramiv, "glGetProgramiv") && ok;
    ok = Load(gl, gl.DeleteProgram, "glDeleteProgram") && ok;
    ok = Load(gl, gl.UseProgram, "glUseProgram") && ok;
    ok = Load(gl, gl.GetUniformLocation, "glGetUniformLocation") && ok;
    ok = Load(gl, gl.UniformMatrix4fv, "glUniformMatrix4fv") && ok;
    ok = Load(gl, gl.Uniform1i, "glUniform1i") && ok;
    ok = Load(gl, gl.GenBuffers, "glGenBuffers") && ok;
    ok = Load(gl, gl.BindBuffer, "glBindBuffer") && ok;
    ok = Load(gl, gl.BufferData, "glBufferData") && ok;
    ok = Load(gl, gl.DeleteBuffers, "glDeleteBuffers") && ok;
    ok = Load(gl, gl.GenVertexArrays, "glGenVertexArrays") && ok;
    ok = Load(gl, gl.BindVertexArray, "glBindVertexArray") && ok;
    ok = Load(gl, gl.DeleteVertexArrays, "glDeleteVertexArrays") && ok;
    ok = Load(gl, gl.EnableVertexAttribArray, "glEnableVertexAttribArray") && ok;
    ok = Load(gl, gl.VertexAttribPointer, "glVertexAttribPointer") && ok;
    ok = Load(gl, gl.ActiveTexture, "glActiveTexture") && ok;
    ok = Load(gl, gl.BlendEquation, "glBlendEquation") && ok;
    ok = Load(gl, gl.BlendFuncSeparate, "glBlendFuncSeparate") && ok;
    ok = Load(gl, gl.DrawElementsBaseVertex, "glDrawElementsBaseVertex") && ok;
    return ok;
}

/* The same GLSL 150 shader pair the in-tree OpenGL3 backend compiles, so the pixels match. */
const char* kVertexShader = "#version 150\n"
                            "uniform mat4 ProjMtx;\n"
                            "in vec2 Position;\n"
                            "in vec2 UV;\n"
                            "in vec4 Color;\n"
                            "out vec2 Frag_UV;\n"
                            "out vec4 Frag_Color;\n"
                            "void main()\n"
                            "{\n"
                            "    Frag_UV = UV;\n"
                            "    Frag_Color = Color;\n"
                            "    gl_Position = ProjMtx * vec4(Position.xy,0,1);\n"
                            "}\n";

const char* kFragmentShader = "#version 150\n"
                              "uniform sampler2D Texture;\n"
                              "in vec2 Frag_UV;\n"
                              "in vec4 Frag_Color;\n"
                              "out vec4 Out_Color;\n"
                              "void main()\n"
                              "{\n"
                              "    Out_Color = Frag_Color * texture(Texture, Frag_UV.st);\n"
                              "}\n";

struct TextureEntry
{
    uint64_t key;
    GLuint texture;
};

struct State
{
    const distimgui_host_services* host;
    Gl gl;
    GLuint program;
    GLint proj_location;
    GLint texture_location;
    GLuint vao;
    GLuint vbo;
    GLuint ebo;
    std::vector<TextureEntry> textures;
};

GLuint Compile(State& state, GLenum type, const char* source)
{
    GLuint shader = state.gl.CreateShader(type);
    state.gl.ShaderSource(shader, 1, &source, nullptr);
    state.gl.CompileShader(shader);
    GLint status = 0;
    state.gl.GetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status == 0)
    {
        char log[512] = {0};
        state.gl.GetShaderInfoLog(shader, sizeof(log), nullptr, log);
        state.host->log(state.host->user, 3, log, static_cast<uint32_t>(std::strlen(log)));
        state.gl.DeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint FindTexture(const State& state, uint64_t key)
{
    for (size_t i = 0; i < state.textures.size(); i++)
    {
        if (state.textures[i].key == key)
        {
            return state.textures[i].texture;
        }
    }
    return 0;
}

void ApplyTextureUpdates(State& state, const distimgui_draw_data* draw_data)
{
    for (uint32_t i = 0; i < draw_data->texture_count; i++)
    {
        const distimgui_texture_update& update = draw_data->textures[i];
        if (update.status == DISTIMGUI_TEXTURE_WANT_DESTROY)
        {
            for (size_t t = 0; t < state.textures.size(); t++)
            {
                if (state.textures[t].key == update.key)
                {
                    glDeleteTextures(1, &state.textures[t].texture);
                    state.textures.erase(state.textures.begin() + static_cast<std::ptrdiff_t>(t));
                    break;
                }
            }
            continue;
        }
        if (update.status == DISTIMGUI_TEXTURE_WANT_CREATE)
        {
            GLuint texture = 0;
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            const bool alpha8 = update.format == DISTIMGUI_TEXTURE_ALPHA8;
            glTexImage2D(GL_TEXTURE_2D,
                         0,
                         alpha8 ? GL_R8 : GL_RGBA8,
                         static_cast<GLsizei>(update.width),
                         static_cast<GLsizei>(update.height),
                         0,
                         alpha8 ? GL_RED : GL_RGBA,
                         GL_UNSIGNED_BYTE,
                         update.pixels);
            state.textures.push_back(TextureEntry{update.key, texture});
        }
        else if (update.status == DISTIMGUI_TEXTURE_WANT_UPDATES)
        {
            const GLuint texture = FindTexture(state, update.key);
            if (texture != 0 && update.pixels != nullptr)
            {
                glBindTexture(GL_TEXTURE_2D, texture);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                const bool alpha8 = update.format == DISTIMGUI_TEXTURE_ALPHA8;
                glTexSubImage2D(GL_TEXTURE_2D,
                                0,
                                0,
                                0,
                                static_cast<GLsizei>(update.width),
                                static_cast<GLsizei>(update.height),
                                alpha8 ? GL_RED : GL_RGBA,
                                GL_UNSIGNED_BYTE,
                                update.pixels);
            }
        }
    }
}

int32_t RendererInit(const distimgui_host_services* host, const void* /*native_params*/, void** out_state, const char** out_reason)
{
    if (host == nullptr || out_state == nullptr)
    {
        if (out_reason != nullptr)
        {
            *out_reason = "host services are required";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    *out_state = nullptr;
    State* state = new State();
    state->host = host;
    state->program = 0;
    state->vao = state->vbo = state->ebo = 0;
    if (!LoadGl(state->gl))
    {
        delete state;
        if (out_reason != nullptr)
        {
            *out_reason = "an OpenGL 3 entry point is missing (is a modern context current?)";
        }
        return DISTIMGUI_PLUGIN_UNSUPPORTED;
    }
    const GLuint vertex = Compile(*state, GL_VERTEX_SHADER, kVertexShader);
    const GLuint fragment = Compile(*state, GL_FRAGMENT_SHADER, kFragmentShader);
    if (vertex == 0 || fragment == 0)
    {
        delete state;
        if (out_reason != nullptr)
        {
            *out_reason = "shader compilation failed";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    state->program = state->gl.CreateProgram();
    state->gl.AttachShader(state->program, vertex);
    state->gl.AttachShader(state->program, fragment);
    state->gl.BindAttribLocation(state->program, 0, "Position");
    state->gl.BindAttribLocation(state->program, 1, "UV");
    state->gl.BindAttribLocation(state->program, 2, "Color");
    state->gl.LinkProgram(state->program);
    state->gl.DeleteShader(vertex);
    state->gl.DeleteShader(fragment);
    GLint linked = 0;
    state->gl.GetProgramiv(state->program, GL_LINK_STATUS, &linked);
    if (linked == 0)
    {
        delete state;
        if (out_reason != nullptr)
        {
            *out_reason = "shader program link failed";
        }
        return DISTIMGUI_PLUGIN_ERROR;
    }
    state->proj_location = state->gl.GetUniformLocation(state->program, "ProjMtx");
    state->texture_location = state->gl.GetUniformLocation(state->program, "Texture");

    state->gl.GenVertexArrays(1, &state->vao);
    state->gl.GenBuffers(1, &state->vbo);
    state->gl.GenBuffers(1, &state->ebo);
    state->gl.BindVertexArray(state->vao);
    state->gl.BindBuffer(GL_ARRAY_BUFFER, state->vbo);
    state->gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, state->ebo);
    const GLsizei stride = static_cast<GLsizei>(sizeof(distimgui_draw_vert));
    state->gl.EnableVertexAttribArray(0);
    state->gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(0));
    state->gl.EnableVertexAttribArray(1);
    state->gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(8));
    state->gl.EnableVertexAttribArray(2);
    state->gl.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, reinterpret_cast<const void*>(16));
    state->gl.BindVertexArray(0);

    *out_state = state;
    return DISTIMGUI_PLUGIN_OK;
}

void RendererShutdown(void* state_ptr)
{
    State* state = static_cast<State*>(state_ptr);
    if (state == nullptr)
    {
        return;
    }
    for (size_t i = 0; i < state->textures.size(); i++)
    {
        glDeleteTextures(1, &state->textures[i].texture);
    }
    if (state->ebo != 0)
    {
        state->gl.DeleteBuffers(1, &state->ebo);
    }
    if (state->vbo != 0)
    {
        state->gl.DeleteBuffers(1, &state->vbo);
    }
    if (state->vao != 0)
    {
        state->gl.DeleteVertexArrays(1, &state->vao);
    }
    if (state->program != 0)
    {
        state->gl.DeleteProgram(state->program);
    }
    delete state;
}

void RendererNewFrame(void* /*state*/) {}

void RendererRenderDrawData(void* state_ptr, const distimgui_draw_data* draw_data)
{
    State* state = static_cast<State*>(state_ptr);
    if (state == nullptr || draw_data == nullptr)
    {
        return;
    }
    ApplyTextureUpdates(*state, draw_data);

    const float framebuffer_width = draw_data->display_size[0] * draw_data->framebuffer_scale[0];
    const float framebuffer_height = draw_data->display_size[1] * draw_data->framebuffer_scale[1];
    if (framebuffer_width <= 0.0f || framebuffer_height <= 0.0f)
    {
        return;
    }

    const float left = draw_data->display_pos[0];
    const float right = draw_data->display_pos[0] + draw_data->display_size[0];
    const float top = draw_data->display_pos[1];
    const float bottom = draw_data->display_pos[1] + draw_data->display_size[1];
    const float ortho[16] = {
        2.0f / (right - left),
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        2.0f / (top - bottom),
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        -1.0f,
        0.0f,
        (right + left) / (left - right),
        (top + bottom) / (bottom - top),
        0.0f,
        1.0f,
    };

    glViewport(0, 0, static_cast<GLsizei>(framebuffer_width), static_cast<GLsizei>(framebuffer_height));
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    state->gl.BlendEquation(GL_FUNC_ADD);
    state->gl.BlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    state->gl.UseProgram(state->program);
    state->gl.UniformMatrix4fv(state->proj_location, 1, GL_FALSE, ortho);
    state->gl.Uniform1i(state->texture_location, 0);
    state->gl.ActiveTexture(GL_TEXTURE0);
    state->gl.BindVertexArray(state->vao);

    for (uint32_t list_index = 0; list_index < draw_data->list_count; list_index++)
    {
        const distimgui_draw_list& list = draw_data->lists[list_index];
        state->gl.BindBuffer(GL_ARRAY_BUFFER, state->vbo);
        state->gl.BufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(list.vertex_count * sizeof(distimgui_draw_vert)), list.verts, GL_STREAM_DRAW);
        state->gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, state->ebo);
        state->gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(list.index_count * list.index_size), list.indices, GL_STREAM_DRAW);

        for (uint32_t command_index = 0; command_index < list.cmd_count; command_index++)
        {
            const distimgui_draw_cmd& command = list.cmds[command_index];
            if (command.has_callback != 0)
            {
                state->host->log(state->host->user, 2, "isolated gl3 renderer: skipping a callback command", 50);
                continue;
            }
            const int clip_x = static_cast<int>(command.clip_rect[0] - draw_data->display_pos[0]);
            const int clip_y = static_cast<int>(command.clip_rect[1] - draw_data->display_pos[1]);
            const int clip_w = static_cast<int>(command.clip_rect[2] - draw_data->display_pos[0]) - clip_x;
            const int clip_h = static_cast<int>(command.clip_rect[3] - draw_data->display_pos[1]) - clip_y;
            glScissor(clip_x, static_cast<int>(framebuffer_height) - (clip_y + clip_h), clip_w, clip_h);

            glBindTexture(GL_TEXTURE_2D, FindTexture(*state, command.texture_key));
            const GLenum index_type = list.index_size == DISTIMGUI_DRAW_INDEX_U16 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT;
            const void* offset = reinterpret_cast<const void*>(static_cast<uintptr_t>(command.idx_offset) * static_cast<uintptr_t>(list.index_size));
            if (command.vtx_offset == 0)
            {
                glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(command.elem_count), index_type, offset);
            }
            else
            {
                state->gl.DrawElementsBaseVertex(
                    GL_TRIANGLES, static_cast<GLsizei>(command.elem_count), index_type, offset, static_cast<GLint>(command.vtx_offset));
            }
        }
    }

    state->gl.BindVertexArray(0);
}

const char* RendererManifest(void)
{
    static const std::string manifest = []()
    {
        distimgui::sdk::Manifest m("acme.renderer.gl3", "Isolated OpenGL 3 renderer", "0.1.0", "isolated");
        m.capability("renderer", "opengl3").capability("textures", "true").requirement("glsl", "150");
        return m.json();
    }();
    return manifest.c_str();
}

const distimgui_renderer_plugin kExport = {
    sizeof(distimgui_renderer_plugin),
    DISTIMGUI_PLUGIN_ISOLATION_C_ABI,
    DISTIMGUI_HOST_SERVICES_VERSION,
    DISTIMGUI_HOST_SERVICES_VERSION,
    "acme.renderer.gl3",
    "Isolated OpenGL 3 renderer",
    "0.1.0",
#if defined(__clang__)
    "clang " __clang_version__,
#elif defined(__GNUC__)
    "gcc " __VERSION__,
#else
    "unknown",
#endif
    &RendererInit,
    &RendererShutdown,
    &RendererNewFrame,
    &RendererRenderDrawData,
    &RendererManifest,
};
}  // namespace

extern "C" DISTIMGUI_PLUGIN_API const distimgui_renderer_plugin* distimgui_renderer_export_v1(void)
{
    return &kExport;
}
