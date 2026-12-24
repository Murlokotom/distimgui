// S8-4: the same user interface, drawn twice — once with direct Dear ImGui calls and once through
// the widget tunnel — must produce identical draw data.
//
// The tunnel is name-addressed: no widget name, parameter list or ordering is compiled into the
// client code. Widgets are added by generating another table, which S8-5 does for a custom widget.

#include "imgui.h"

#include "../host/sha256.h"
#include "dist/distimgui_renderer_null.h"
#include "tunnel/distimgui_tunnel.h"
#include "tunnel/distimgui_tunnel_imgui.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
int g_failures = 0;

#define CHECK(condition, what)                                                   \
    do                                                                           \
    {                                                                            \
        if (!(condition))                                                        \
        {                                                                        \
            std::fprintf(stderr, "FAIL %s (%s:%d)\n", what, __FILE__, __LINE__); \
            g_failures++;                                                        \
        }                                                                        \
    } while (0)

bool g_tunnel = false;
bool g_window_open = true;
bool g_toggle = true;
bool g_section_open = true;
float g_gain = 0.5f;
float g_pan = -0.25f;
float g_offset[2] = {1.0f, 2.0f};
float g_tint[4] = {0.9f, 0.4f, 0.2f, 1.0f};
float g_values[32] = {};
int g_count = 7;

int Exec(distimgui_call* call, int* result)
{
    const int code = distimgui_call_exec(call, result);
    if (code != DISTIMGUI_CALL_OK)
    {
        std::fprintf(stderr, "tunnel: %s failed: %s\n", call != nullptr ? "call" : "?", distimgui_call_error(call));
    }
    return code;
}

bool Begin(const char* name, bool* open)
{
    if (!g_tunnel)
    {
        return ImGui::Begin(name, open);
    }
    distimgui_call* call = distimgui_call_begin("imgui", "Begin");
    distimgui_call_push_str(call, name);
    int state = *open ? 1 : 0;
    distimgui_call_push_bool(call, &state);
    int visible = 0;
    Exec(call, &visible);
    distimgui_call_end(call);
    *open = state != 0;
    return visible != 0;
}

void End()
{
    if (!g_tunnel)
    {
        ImGui::End();
        return;
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "End");
    Exec(call, nullptr);
    distimgui_call_end(call);
}

void TextUnformatted(const char* text)
{
    if (!g_tunnel)
    {
        ImGui::TextUnformatted(text);
        return;
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "TextUnformatted");
    distimgui_call_push_str(call, text);
    Exec(call, nullptr);
    distimgui_call_end(call);
}

bool Button(const char* label)
{
    if (!g_tunnel)
    {
        return ImGui::Button(label);
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "Button");
    distimgui_call_push_str(call, label);
    int pressed = 0;
    Exec(call, &pressed);
    distimgui_call_end(call);
    return pressed != 0;
}

bool Checkbox(const char* label, bool* value)
{
    if (!g_tunnel)
    {
        return ImGui::Checkbox(label, value);
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "Checkbox");
    distimgui_call_push_str(call, label);
    int state = *value ? 1 : 0;
    distimgui_call_push_bool(call, &state);
    int changed = 0;
    Exec(call, &changed);
    distimgui_call_end(call);
    *value = state != 0;
    return changed != 0;
}

bool SliderFloat(const char* label, float* value, float minimum, float maximum)
{
    if (!g_tunnel)
    {
        return ImGui::SliderFloat(label, value, minimum, maximum);
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "SliderFloat");
    distimgui_call_push_str(call, label);
    distimgui_call_push_float(call, value);
    distimgui_call_push_float(call, &minimum);
    distimgui_call_push_float(call, &maximum);
    int changed = 0;
    Exec(call, &changed);
    distimgui_call_end(call);
    return changed != 0;
}

bool InputInt(const char* label, int* value)
{
    if (!g_tunnel)
    {
        return ImGui::InputInt(label, value);
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "InputInt");
    distimgui_call_push_str(call, label);
    distimgui_call_push_int(call, value);
    int changed = 0;
    Exec(call, &changed);
    distimgui_call_end(call);
    return changed != 0;
}

bool DragFloat2(const char* label, float* values)
{
    if (!g_tunnel)
    {
        return ImGui::DragFloat2(label, values);
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "DragFloat2");
    distimgui_call_push_str(call, label);
    distimgui_call_push_floats(call, values, 2);
    int changed = 0;
    Exec(call, &changed);
    distimgui_call_end(call);
    return changed != 0;
}

bool ColorEdit4(const char* label, float* color)
{
    if (!g_tunnel)
    {
        return ImGui::ColorEdit4(label, color);
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "ColorEdit4");
    distimgui_call_push_str(call, label);
    distimgui_call_push_floats(call, color, 4);
    int changed = 0;
    Exec(call, &changed);
    distimgui_call_end(call);
    return changed != 0;
}

void PlotLines(const char* label, const float* values, int count)
{
    if (!g_tunnel)
    {
        ImGui::PlotLines(label, values, count);
        return;
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "PlotLines");
    distimgui_call_push_str(call, label);
    distimgui_call_push_floats(call, const_cast<float*>(values), static_cast<uint32_t>(count));
    Exec(call, nullptr);
    distimgui_call_end(call);
}

void ProgressBar(float fraction)
{
    if (!g_tunnel)
    {
        ImGui::ProgressBar(fraction);
        return;
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "ProgressBar");
    distimgui_call_push_float(call, &fraction);
    Exec(call, nullptr);
    distimgui_call_end(call);
}

bool CollapsingHeader(const char* label)
{
    if (!g_tunnel)
    {
        return ImGui::CollapsingHeader(label);
    }
    distimgui_call* call = distimgui_call_begin(nullptr, "CollapsingHeader");
    distimgui_call_push_str(call, label);
    int open = 0;
    Exec(call, &open);
    distimgui_call_end(call);
    return open != 0;
}

bool CollapsingHeader(const char* label, bool* open)
{
    if (!g_tunnel)
    {
        return ImGui::CollapsingHeader(label, open);
    }
    // Same name, different slots: the registry tries the overloads in order (ADR 0012).
    distimgui_call* call = distimgui_call_begin(nullptr, "CollapsingHeader");
    distimgui_call_push_str(call, label);
    int state = *open ? 1 : 0;
    distimgui_call_push_bool(call, &state);
    int visible = 0;
    Exec(call, &visible);
    distimgui_call_end(call);
    *open = state != 0;
    return visible != 0;
}

// The user interface under test. It calls the wrappers above, never Dear ImGui widgets directly, so
// the very same code runs both passes.
void Ui()
{
    ImGui::SetNextWindowSize(ImVec2(520.0f, 460.0f), ImGuiCond_Always);
    Begin("widget tunnel", &g_window_open);

    TextUnformatted("same code, two routing paths");
    if (Button("press me"))
    {
        g_count++;
    }
    Checkbox("toggle", &g_toggle);
    SliderFloat("gain", &g_gain, 0.0f, 2.0f);
    InputInt("count", &g_count);
    DragFloat2("offset", g_offset);
    ColorEdit4("tint", g_tint);
    PlotLines("signal", g_values, 32);
    ProgressBar(g_gain * 0.5f);

    if (CollapsingHeader("details"))
    {
        TextUnformatted("inside the collapsing header");
    }
    CollapsingHeader("with state", &g_section_open);

    End();
}

void HashDrawData(distimgui::Sha256& sha, ImDrawData* draw_data)
{
    const uint32_t list_count = static_cast<uint32_t>(draw_data->CmdListsCount);
    sha.Update(&list_count, sizeof(list_count));
    for (int list_index = 0; list_index < draw_data->CmdListsCount; list_index++)
    {
        const ImDrawList* list = draw_data->CmdLists[list_index];
        const uint32_t vertex_count = static_cast<uint32_t>(list->VtxBuffer.Size);
        const uint32_t index_count = static_cast<uint32_t>(list->IdxBuffer.Size);
        sha.Update(&vertex_count, sizeof(vertex_count));
        sha.Update(&index_count, sizeof(index_count));
        for (int vertex_index = 0; vertex_index < list->VtxBuffer.Size; vertex_index++)
        {
            const ImDrawVert& vertex = list->VtxBuffer[vertex_index];
            const float position_uv[4] = {vertex.pos.x, vertex.pos.y, vertex.uv.x, vertex.uv.y};
            sha.Update(position_uv, sizeof(position_uv));
            sha.Update(&vertex.col, sizeof(vertex.col));
        }
        for (int index_index = 0; index_index < list->IdxBuffer.Size; index_index++)
        {
            const uint16_t index = static_cast<uint16_t>(list->IdxBuffer[index_index]);
            sha.Update(&index, sizeof(index));
        }
        for (int command_index = 0; command_index < list->CmdBuffer.Size; command_index++)
        {
            const uint32_t elements = static_cast<uint32_t>(list->CmdBuffer[command_index].ElemCount);
            sha.Update(&elements, sizeof(elements));
        }
    }
}

std::string RunPass(bool tunnel)
{
    g_tunnel = tunnel;
    g_window_open = true;
    g_toggle = true;
    g_section_open = true;
    g_gain = 0.5f;
    g_pan = -0.25f;
    g_offset[0] = 1.0f;
    g_offset[1] = 2.0f;
    g_tint[0] = 0.9f;
    g_tint[1] = 0.4f;
    g_tint[2] = 0.2f;
    g_tint[3] = 1.0f;
    g_count = 7;
    for (int i = 0; i < 32; i++)
    {
        g_values[i] = std::sin(static_cast<float>(i) * 0.2f);
    }

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(520.0f, 460.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    io.AddMousePosEvent(-3.402823466e+38F, -3.402823466e+38F);

    // The null renderer builds and uploads the font atlas, exactly as a real backend would.
    if (distimgui_null_init() != 0)
    {
        std::fprintf(stderr, "null renderer failed\n");
        g_failures++;
    }

    distimgui::Sha256 sha;
    for (int frame = 0; frame < 12; frame++)
    {
        distimgui_null_new_frame();
        ImGui::NewFrame();
        Ui();
        ImGui::Render();
        HashDrawData(sha, ImGui::GetDrawData());
    }

    const std::string digest = distimgui::Sha256::Hex(sha.Final());
    distimgui_null_shutdown();
    ImGui::DestroyContext();
    return digest;
}

// Reflection and error handling, independent of drawing.
void CheckDescribeAndErrors()
{
    distimgui_signature signature = {};
    CHECK(distimgui_call_describe(nullptr, "SliderFloat", &signature) == DISTIMGUI_CALL_OK, "describe SliderFloat");
    CHECK(std::strcmp(signature.module, "imgui") == 0, "describe module");
    CHECK(signature.min_args == 4u && signature.max_args == 6u, "describe SliderFloat arity");
    CHECK(signature.kinds[0] == DISTIMGUI_ARG_STR && signature.kinds[1] == DISTIMGUI_ARG_FLOAT && signature.kinds[2] == DISTIMGUI_ARG_FLOAT &&
              signature.kinds[3] == DISTIMGUI_ARG_FLOAT && signature.kinds[4] == DISTIMGUI_ARG_STR && signature.kinds[5] == DISTIMGUI_ARG_INT,
          "describe SliderFloat kinds");
    CHECK(signature.returns == 1u, "describe SliderFloat returns");

    CHECK(distimgui_call_describe(nullptr, "ColorEdit4", &signature) == DISTIMGUI_CALL_OK, "describe ColorEdit4");
    CHECK(signature.kinds[1] == DISTIMGUI_ARG_FLOATS, "describe ColorEdit4 array slot");

    CHECK(distimgui_call_describe(nullptr, "Checkbox", &signature) == DISTIMGUI_CALL_OK, "describe Checkbox");
    CHECK(signature.min_args == 2u && signature.max_args == 2u, "describe Checkbox arity");

    CHECK(distimgui_call_describe(nullptr, "NoSuchWidget", &signature) == DISTIMGUI_CALL_UNKNOWN_FUNCTION, "describe unknown");

    distimgui_call* call = distimgui_call_begin(nullptr, "NoSuchWidget");
    CHECK(distimgui_call_exec(call, nullptr) == DISTIMGUI_CALL_UNKNOWN_FUNCTION, "unknown function");
    CHECK(std::strstr(distimgui_call_error(call), "unknown function") != nullptr, "unknown function message");
    distimgui_call_end(call);

    float value = 0.0f;
    call = distimgui_call_begin(nullptr, "Button");
    distimgui_call_push_float(call, &value);
    CHECK(distimgui_call_exec(call, nullptr) == DISTIMGUI_CALL_KIND_MISMATCH, "kind mismatch");
    CHECK(std::strstr(distimgui_call_error(call), "mismatch") != nullptr, "kind mismatch message");
    distimgui_call_end(call);

    call = distimgui_call_begin(nullptr, "Button");
    CHECK(distimgui_call_exec(call, nullptr) == DISTIMGUI_CALL_TOO_FEW_ARGS, "too few");
    distimgui_call_end(call);

    const char* label = "Button";
    call = distimgui_call_begin(nullptr, "Button");
    int extra = 0;
    distimgui_call_push_str(call, label);
    distimgui_call_push_str(call, "extra");
    distimgui_call_push_str(call, "extra");
    CHECK(distimgui_call_exec(call, &extra) == DISTIMGUI_CALL_TOO_MANY_ARGS, "too many");
    distimgui_call_end(call);

    // Write-back: the module writes into the caller's storage, so the caller keeps ownership.
    ImGui::CreateContext();
    ImGui::GetIO().DisplaySize = ImVec2(300.0f, 200.0f);
    ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().Fonts->AddFontDefault();
    distimgui_null_init();
    distimgui_null_new_frame();
    ImGui::NewFrame();
    ImGui::Begin("write-back");
    bool toggle = true;
    CHECK(Checkbox("tunnel checkbox", &toggle) == false, "checkbox is not pressed");
    CHECK(toggle == true, "checkbox keeps its value through the tunnel");
    float gain = 0.75f;
    SliderFloat("tunnel slider", &gain, 0.0f, 1.0f);
    CHECK(std::fabs(gain - 0.75f) < 1e-6f, "slider value survives the tunnel");
    ImGui::End();
    ImGui::Render();
    distimgui_null_shutdown();
    ImGui::DestroyContext();
}
}  // namespace

int main()
{
    if (!distimgui::Sha256::SelfTest())
    {
        std::fprintf(stderr, "sha256 self-test failed\n");
        return 1;
    }

    distimgui_tunnel_register_imgui();

    distimgui_signature signature = {};
    CHECK(distimgui_call_describe(nullptr, "Button", &signature) == DISTIMGUI_CALL_OK, "table registered");

    std::printf("tunnel: registered, describing worked\n");
    CheckDescribeAndErrors();

    const std::string direct = RunPass(false);
    const std::string tunnelled = RunPass(true);
    std::printf("direct   : %s\n", direct.c_str());
    std::printf("tunnelled: %s\n", tunnelled.c_str());
    if (direct != tunnelled)
    {
        std::fprintf(stderr, "FAIL the tunnel changed the draw data\n");
        g_failures++;
    }

    if (g_failures != 0)
    {
        std::fprintf(stderr, "tunnel parity: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("tunnel parity: ok\n");
    return 0;
}
