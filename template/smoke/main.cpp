// Headless check for the template module: the same gauge drawn directly and through the tunnel must
// produce identical geometry. This is the pattern to copy for any custom widget.

#include "imgui.h"

#include "dist/distimgui_renderer_null.h"
#include "example/gauge.h"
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

float g_value = 0.7f;
float g_color[4] = {0.9f, 0.4f, 0.2f, 1.0f};
float g_size[2] = {180.0f, 100.0f};

// Four variants: full and defaulted, each drawn directly and through the tunnel. The defaulted pair
// also demonstrates the prefix rule — two slots reach the same call as three explicit arguments.
void DrawDirectFull()
{
    ImGui::Begin("gauge");
    example_gauge("gauge", &g_value, g_size, g_color);
    ImGui::End();
}

void DrawTunnelFull()
{
    ImGui::Begin("gauge");
    distimgui_call* call = distimgui_call_begin("example", "Gauge");
    distimgui_call_push_str(call, "gauge");
    distimgui_call_push_float(call, &g_value);
    distimgui_call_push_vec2(call, g_size);
    distimgui_call_push_vec4(call, g_color);
    int clicked = 0;
    CHECK(distimgui_call_exec(call, &clicked) == DISTIMGUI_CALL_OK, "full gauge call");
    distimgui_call_end(call);
    ImGui::End();
}

void DrawDirectDefaults()
{
    ImGui::Begin("gauge");
    example_gauge("gauge", &g_value, nullptr, nullptr);
    ImGui::End();
}

void DrawTunnelPrefix()
{
    ImGui::Begin("gauge");
    distimgui_call* call = distimgui_call_begin("example", "Gauge");
    distimgui_call_push_str(call, "gauge");
    distimgui_call_push_float(call, &g_value);
    int clicked = 0;
    CHECK(distimgui_call_exec(call, &clicked) == DISTIMGUI_CALL_OK, "prefix gauge call");
    distimgui_call_end(call);
    ImGui::End();
}

uint32_t HashDrawData(ImDrawData* draw_data)
{
    // FNV-1a over vertices and indices: enough to prove two frames are identical.
    uint32_t hash = 2166136261u;
    for (int list_index = 0; list_index < draw_data->CmdListsCount; list_index++)
    {
        const ImDrawList* list = draw_data->CmdLists[list_index];
        for (int vertex_index = 0; vertex_index < list->VtxBuffer.Size; vertex_index++)
        {
            const ImDrawVert& vertex = list->VtxBuffer[vertex_index];
            const float values[4] = {vertex.pos.x, vertex.pos.y, vertex.uv.x, vertex.uv.y};
            const unsigned char* bytes = reinterpret_cast<const unsigned char*>(values);
            for (size_t i = 0; i < sizeof(values); i++)
            {
                hash = (hash ^ bytes[i]) * 16777619u;
            }
            hash = (hash ^ vertex.col) * 16777619u;
        }
        for (int index_index = 0; index_index < list->IdxBuffer.Size; index_index++)
        {
            hash = (hash ^ static_cast<uint16_t>(list->IdxBuffer[index_index])) * 16777619u;
        }
    }
    return hash;
}

uint32_t RunPass(void (*draw)())
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(320.0f, 240.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    io.AddMousePosEvent(-3.402823466e+38F, -3.402823466e+38F);
    distimgui_null_init();

    uint32_t hash = 0;
    for (int frame = 0; frame < 4; frame++)
    {
        distimgui_null_new_frame();
        ImGui::NewFrame();
        draw();
        ImGui::Render();
        hash = HashDrawData(ImGui::GetDrawData());
    }

    distimgui_null_shutdown();
    ImGui::DestroyContext();
    return hash;
}
}  // namespace

int main()
{
    example_register_tunnel();

    const distimgui_module_info* info = example_module_info();
    CHECK(std::strcmp(info->module_id, "example.widgets") == 0, "module id");
    CHECK(distimgui_compat_check(&info->compat[0], IMGUI_VERSION_NUM, DISTIMGUI_ABI_VERSION, distimgui_host_features(), nullptr) == 0,
          "declared range accepts this Dear ImGui");

    const uint32_t direct_full = RunPass(&DrawDirectFull);
    const uint32_t tunnel_full = RunPass(&DrawTunnelFull);
    std::printf("full   : direct %08x tunnel %08x\n", direct_full, tunnel_full);
    CHECK(direct_full == tunnel_full, "the tunnel draws the same gauge (full slots)");

    const uint32_t direct_defaults = RunPass(&DrawDirectDefaults);
    const uint32_t tunnel_prefix = RunPass(&DrawTunnelPrefix);
    std::printf("prefix : direct %08x tunnel %08x\n", direct_defaults, tunnel_prefix);
    CHECK(direct_defaults == tunnel_prefix, "a prefix of slots equals the explicit defaults");

    if (g_failures != 0)
    {
        std::fprintf(stderr, "template smoke: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("template smoke: ok\n");
    return 0;
}
