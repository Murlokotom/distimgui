// S8-5: a widget that Dear ImGui does not have, with parameters Dear ImGui does not have, drawn
// twice — directly and through the tunnel — with identical draw data.
//
// This is the case the tunnel exists for: a custom widget library publishes its own table, and the
// caller addresses it as ("custom", "GradientButton") without compiling its signature in.

#include "imgui.h"

#include "../host/sha256.h"
#include "custom/distimgui_custom_widgets.h"
#include "dist/distimgui_renderer_null.h"
#include "tunnel/distimgui_tunnel.h"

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

float g_top[4] = {0.90f, 0.45f, 0.20f, 1.0f};
float g_bottom[4] = {0.35f, 0.10f, 0.05f, 1.0f};
float g_size[2] = {180.0f, 36.0f};

int GradientButtonFull(const char* label)
{
    if (!g_tunnel)
    {
        return distimgui_gradient_button(label, g_top, g_bottom, g_size, 1);
    }
    distimgui_call* call = distimgui_call_begin("custom", "GradientButton");
    distimgui_call_push_str(call, label);
    distimgui_call_push_vec4(call, g_top);
    distimgui_call_push_vec4(call, g_bottom);
    distimgui_call_push_vec2(call, g_size);
    int enabled = 1;
    distimgui_call_push_int(call, &enabled);
    int pressed = 0;
    if (distimgui_call_exec(call, &pressed) != DISTIMGUI_CALL_OK)
    {
        std::fprintf(stderr, "tunnel: %s\n", distimgui_call_error(call));
        g_failures++;
    }
    distimgui_call_end(call);
    return pressed;
}

// Prefix only: colours, no size, no enabled. The module supplies its defaults.
int GradientButtonDefaults(const char* label)
{
    if (!g_tunnel)
    {
        return distimgui_gradient_button(label, g_top, g_bottom, nullptr, 1);
    }
    distimgui_call* call = distimgui_call_begin("custom", "GradientButton");
    distimgui_call_push_str(call, label);
    distimgui_call_push_vec4(call, g_top);
    distimgui_call_push_vec4(call, g_bottom);
    int pressed = 0;
    if (distimgui_call_exec(call, &pressed) != DISTIMGUI_CALL_OK)
    {
        std::fprintf(stderr, "tunnel: %s\n", distimgui_call_error(call));
        g_failures++;
    }
    distimgui_call_end(call);
    return pressed;
}

// Label only: every optional parameter comes from the module.
int GradientButtonLabelOnly(const char* label)
{
    if (!g_tunnel)
    {
        return distimgui_gradient_button(label, nullptr, nullptr, nullptr, 1);
    }
    distimgui_call* call = distimgui_call_begin("custom", "GradientButton");
    distimgui_call_push_str(call, label);
    int pressed = 0;
    if (distimgui_call_exec(call, &pressed) != DISTIMGUI_CALL_OK)
    {
        std::fprintf(stderr, "tunnel: %s\n", distimgui_call_error(call));
        g_failures++;
    }
    distimgui_call_end(call);
    return pressed;
}

int GradientButtonDisabled(const char* label)
{
    if (!g_tunnel)
    {
        return distimgui_gradient_button(label, g_top, g_bottom, g_size, 0);
    }
    distimgui_call* call = distimgui_call_begin("custom", "GradientButton");
    distimgui_call_push_str(call, label);
    distimgui_call_push_vec4(call, g_top);
    distimgui_call_push_vec4(call, g_bottom);
    distimgui_call_push_vec2(call, g_size);
    int enabled = 0;
    distimgui_call_push_int(call, &enabled);
    int pressed = 0;
    if (distimgui_call_exec(call, &pressed) != DISTIMGUI_CALL_OK)
    {
        std::fprintf(stderr, "tunnel: %s\n", distimgui_call_error(call));
        g_failures++;
    }
    distimgui_call_end(call);
    return pressed;
}

void Ui()
{
    ImGui::SetNextWindowSize(ImVec2(420.0f, 380.0f), ImGuiCond_Always);
    ImGui::Begin("custom widget");
    ImGui::TextUnformatted("a widget Dear ImGui does not have");
    GradientButtonFull("deploy");
    GradientButtonDefaults("restart");
    GradientButtonLabelOnly("inspect");
    GradientButtonDisabled("delete");
    ImGui::End();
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

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(420.0f, 380.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    io.AddMousePosEvent(-3.402823466e+38F, -3.402823466e+38F);

    if (distimgui_null_init() != 0)
    {
        std::fprintf(stderr, "null renderer failed\n");
        g_failures++;
    }

    distimgui::Sha256 sha;
    for (int frame = 0; frame < 10; frame++)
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

void CheckSignatureAndErrors()
{
    distimgui_signature signature = {};
    CHECK(distimgui_call_describe("custom", "GradientButton", &signature) == DISTIMGUI_CALL_OK, "describe GradientButton");
    CHECK(std::strcmp(signature.module, "custom") == 0, "describe module name");
    CHECK(signature.min_args == 1u && signature.max_args == 5u, "describe arity");
    CHECK(signature.returns == 1u, "describe returns");
    CHECK(signature.kinds[0] == DISTIMGUI_ARG_STR, "describe label kind");
    CHECK(signature.kinds[1] == DISTIMGUI_ARG_VEC4 && signature.kinds[2] == DISTIMGUI_ARG_VEC4, "describe colours");
    CHECK(signature.kinds[3] == DISTIMGUI_ARG_VEC2 && signature.kinds[4] == DISTIMGUI_ARG_INT, "describe tail");

    // The module is addressed by name: "custom" does not use the "imgui" table.
    CHECK(distimgui_call_describe("imgui", "GradientButton", &signature) == DISTIMGUI_CALL_UNKNOWN_FUNCTION, "custom widget is not visible as imgui");
    CHECK(distimgui_call_describe("custom", "Button", &signature) == DISTIMGUI_CALL_UNKNOWN_FUNCTION, "imgui widget is not visible as custom");

    distimgui_call* call = distimgui_call_begin("custom", "GradientButton");
    int wrong = 0;
    distimgui_call_push_int(call, &wrong);
    CHECK(distimgui_call_exec(call, nullptr) == DISTIMGUI_CALL_KIND_MISMATCH, "label must be a string");
    distimgui_call_end(call);

    call = distimgui_call_begin("custom", "GradientButton");
    CHECK(distimgui_call_exec(call, nullptr) == DISTIMGUI_CALL_TOO_FEW_ARGS, "the label is required");
    distimgui_call_end(call);
}
}  // namespace

int main()
{
    if (!distimgui::Sha256::SelfTest())
    {
        std::fprintf(stderr, "sha256 self-test failed\n");
        return 1;
    }

    distimgui_tunnel_register_custom_widgets();
    CheckSignatureAndErrors();

    const std::string direct = RunPass(false);
    const std::string tunnelled = RunPass(true);
    std::printf("direct   : %s\n", direct.c_str());
    std::printf("tunnelled: %s\n", tunnelled.c_str());
    if (direct != tunnelled)
    {
        std::fprintf(stderr, "FAIL the tunnel changed the custom widget's draw data\n");
        g_failures++;
    }

    if (g_failures != 0)
    {
        std::fprintf(stderr, "custom widget tunnel: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("custom widget tunnel: ok\n");
    return 0;
}
