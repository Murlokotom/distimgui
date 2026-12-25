// Host side of the isolated plugin test (ADR 0018):
//   - the plugin is built with no Dear ImGui header and no link dependency on this executable;
//   - a host whose renderer cannot do RGBA32 refuses the plugin without crashing and keeps working;
//   - the plugin's Gauge, drawn through the tunnel and the host services, hashes identically to a
//     gauge drawn directly by the host;
//   - the plugin's own texture goes through the host's texture pipeline.

#include "imgui.h"

#include "dist/distimgui_renderer_null.h"
#include "host/distimgui_host.h"
#include "host/distimgui_host_services.h"
#include "host/distimgui_plugin.h"
#include "loader/distimgui_loader.h"
#include "renderer/distimgui_renderer_caps.h"
#include "sdk/distimgui_client.hpp"
#include "sdk/distimgui_manifest.hpp"
#include "tunnel/distimgui_tunnel.h"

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

float g_value = 0.62f;
float g_size[2] = {180.0f, 100.0f};
float g_color[4] = {0.9f, 0.45f, 0.2f, 1.0f};
float g_badge_size[2] = {64.0f, 64.0f};
float g_badge_tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};

const char* g_plugin_path = nullptr;

void SetCaps(const char* backend, uint32_t formats)
{
    distimgui_render_caps caps = {};
    caps.struct_size = sizeof(caps);
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", backend);
    caps.pixel_formats = formats;
    caps.max_texture_size = 16384u;
    caps.native_texture_kind = DISTIMGUI_NATIVE_TEXTURE_NONE;
    caps.flags = DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES;
    distimgui_host_services_set_render_caps(&caps);
}

void BeginContext()
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(420.0f, 320.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    io.AddMousePosEvent(-3.402823466e+38F, -3.402823466e+38F);
    distimgui_null_init();
}

void EndContext()
{
    distimgui_null_shutdown();
    ImGui::DestroyContext();
}

void FrameBegin()
{
    distimgui_null_new_frame();
    ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(300.0f, 240.0f), ImGuiCond_Always);
    ImGui::NewFrame();
    ImGui::Begin("isolated");
}

void FrameEnd(ImDrawData** out_draw_data)
{
    ImGui::End();
    ImGui::Render();
    ImDrawData* draw_data = ImGui::GetDrawData();
    distimgui_null_render_draw_data(draw_data);
    distimgui_host_services_poll();
    if (out_draw_data != nullptr)
    {
        *out_draw_data = draw_data;
    }
}

uint32_t HashGeometry(ImDrawData* draw_data)
{
    uint32_t hash = 2166136261u;
    const int lists = draw_data->CmdLists.Size;
    hash = (hash ^ static_cast<uint32_t>(lists)) * 16777619u;
    for (int list_index = 0; list_index < lists; list_index++)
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
        for (int command_index = 0; command_index < list->CmdBuffer.Size; command_index++)
        {
            hash = (hash ^ list->CmdBuffer[command_index].ElemCount) * 16777619u;
        }
    }
    return hash;
}

/* The plugin's Gauge, called by name through the tunnel. */
void DrawPluginGauge()
{
    distimgui::client::Call call("acme", "Gauge");
    call.str("gauge").f(&g_value).v2(g_size).v4(g_color);
    int clicked = 0;
    CHECK(call.exec(&clicked) == DISTIMGUI_CALL_OK, "gauge call");
}

/* The same gauge drawn by the host directly: the geometry the plugin's host-service calls produce. */
void DrawReferenceGauge()
{
    float fraction = g_value;
    fraction = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);
    float color[4];
    for (int i = 0; i < 4; i++)
    {
        color[i] = g_color[i] < 0.0f ? 0.0f : (g_color[i] > 1.0f ? 1.0f : g_color[i]);
    }
    const float size_x = g_size[0];
    const float size_y = g_size[1];
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float center_x = origin.x + size_x * 0.5f;
    const float center_y = origin.y + size_y * 0.85f;
    const float radius = (size_x < size_y * 1.6f ? size_x : size_y * 1.6f) * 0.45f;

    ImGui::InvisibleButton("gauge", ImVec2(size_x, size_y));
    ImDrawList* draw = ImGui::GetWindowDrawList();

    const ImU32 track = ImGui::GetColorU32(ImVec4(0.18f, 0.18f, 0.20f, 1.0f));
    const ImU32 needle = ImGui::GetColorU32(ImVec4(color[0], color[1], color[2], color[3]));
    const ImU32 text_color = ImGui::GetColorU32(ImVec4(0.85f, 0.85f, 0.88f, 1.0f));

    const float start = 3.14159265f;
    const float angle = start + 3.14159265f * fraction;
    draw->PathArcTo(ImVec2(center_x, center_y), radius, start, 2.0f * 3.14159265f, 32);
    draw->PathStroke(track, 0, 6.0f);
    draw->PathArcTo(ImVec2(center_x, center_y), radius, start, angle, 32);
    draw->PathStroke(needle, 0, 6.0f);

    const float tip_x = center_x + static_cast<float>(std::cos(static_cast<double>(angle))) * radius;
    const float tip_y = center_y + static_cast<float>(std::sin(static_cast<double>(angle))) * radius;
    draw->AddLine(ImVec2(center_x, center_y), ImVec2(tip_x, tip_y), needle, 2.0f);
    draw->AddCircleFilled(ImVec2(center_x, center_y), 4.0f, needle, 12);

    const ImVec2 text_size = ImGui::CalcTextSize("gauge");
    draw->AddText(ImVec2(center_x - text_size.x * 0.5f, center_y + 6.0f), text_color, "gauge");
}

void DrawPluginGaugeAndBadge()
{
    DrawPluginGauge();
    distimgui::client::Call call("acme", "TextureBadge");
    call.str("badge").v2(g_badge_size).v4(g_badge_tint);
    int clicked = 0;
    CHECK(call.exec(&clicked) == DISTIMGUI_CALL_OK, "badge call");
}

/* Opens a context, initialises the plugin in it, runs frames and returns the last geometry hash. */
template <typename Draw> uint32_t RunPass(distimgui_plugin_handle* plugin, Draw draw, int* out_texture_count, int* out_vertices)
{
    BeginContext();
    const char* reason = nullptr;
    const int32_t code = distimgui_loader_plugin_init(plugin, distimgui_host_services_instance(), &reason);
    CHECK(code == DISTIMGUI_PLUGIN_OK, reason != nullptr && reason[0] != '\0' ? reason : "plugin init in pass");

    uint32_t hash = 0;
    int textures = 0;
    int vertices = 0;
    for (int frame = 0; frame < 6; frame++)
    {
        FrameBegin();
        draw();
        ImDrawData* draw_data = nullptr;
        FrameEnd(&draw_data);
        hash = HashGeometry(draw_data);
        textures = draw_data->Textures != nullptr ? draw_data->Textures->Size : 0;
        vertices = draw_data->TotalVtxCount;
    }
    if (out_texture_count != nullptr)
    {
        *out_texture_count = textures;
    }
    if (out_vertices != nullptr)
    {
        *out_vertices = vertices;
    }

    distimgui_loader_plugin_shutdown(plugin);
    // Let the renderer release the plugin's texture, then let the host free it.
    FrameBegin();
    ImDrawData* unused = nullptr;
    FrameEnd(&unused);
    EndContext();
    return hash;
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: isolated_plugin_test <path-to-plugin>\n");
        return 2;
    }
    g_plugin_path = argv[1];

    // The linked null renderer module reports what it can do; the host publishes it to plugins.
    distimgui_render_caps queried = {};
    CHECK(distimgui_renderer_caps(&queried) == 0, "the renderer module reports its caps");
    CHECK(queried.backend[0] != '\0', "the renderer names its backend");
    CHECK((queried.pixel_formats & DISTIMGUI_TEXTURE_RGBA32) != 0, "RGBA32 is reported");
    std::printf("renderer caps: backend %s\n", queried.backend);
    distimgui_host_services_set_render_caps(&queried);

    // 1. Open the plugin and inspect what it says about itself.
    distimgui_plugin_handle* plugin = distimgui_loader_plugin_open(g_plugin_path);
    CHECK(plugin != nullptr, distimgui_loader_error());
    if (plugin == nullptr)
    {
        std::fprintf(stderr, "cannot open %s: %s\n", g_plugin_path, distimgui_loader_error());
        return 1;
    }
    const distimgui_plugin_info* info = distimgui_loader_plugin_info(plugin);
    CHECK(info != nullptr && std::strcmp(info->module_id, "acme.gauge") == 0, "module id from the export descriptor");
    CHECK(info != nullptr && info->isolation == DISTIMGUI_PLUGIN_ISOLATION_C_ABI, "isolation");
    CHECK(info != nullptr && info->compiler != nullptr && info->compiler[0] != '\0', "compiler is reported");
    std::printf(
        "plugin: %s %s (%s), services %u..%u\n", info->module_id, info->module_version, info->compiler, info->services_min, info->services_max);

    const char* manifest = distimgui_loader_plugin_manifest(plugin);
    distimgui::manifest::Document document;
    std::string parse_error;
    CHECK(distimgui::manifest::parse(manifest, document, &parse_error), parse_error.c_str());
    CHECK(document.schema == "distimgui.plugin/1", "manifest schema");
    CHECK(document.module_id == "acme.gauge", "manifest module id");
    CHECK(document.isolation == "c-abi", "manifest isolation");
    CHECK(document.services_min == static_cast<int>(DISTIMGUI_HOST_SERVICES_VERSION) &&
              document.services_max == static_cast<int>(DISTIMGUI_HOST_SERVICES_VERSION),
          "manifest services range");
    CHECK(document.widgets.size() == 3u, "manifest lists three widgets");
    const distimgui::manifest::Widget* gauge = document.find("acme", "Gauge");
    CHECK(gauge != nullptr, "manifest lists Gauge");
    if (gauge != nullptr)
    {
        CHECK(gauge->slots.size() == 4u && gauge->slots[0] == "str" && gauge->slots[1] == "float" && gauge->slots[2] == "vec2" &&
                  gauge->slots[3] == "vec4",
              "Gauge slot kinds");
        CHECK(gauge->min_args == 1 && gauge->max_args == 4 && gauge->returns == "int", "Gauge signature");
        CHECK(!gauge->description.empty(), "Gauge has a description");
    }
    const distimgui::manifest::Widget* badge = document.find("acme", "TextureBadge");
    CHECK(badge != nullptr && badge->slots.size() == 3u && badge->min_args == 1 && badge->max_args == 3, "manifest lists TextureBadge");
    const distimgui::manifest::Widget* bump = document.find("acme", "Bump");
    CHECK(bump != nullptr && bump->slots.size() == 1u && bump->slots[0] == "int" && bump->min_args == 1 && bump->max_args == 1 &&
              bump->returns == "int",
          "manifest lists Bump");
    const std::string* format = document.requirement("texture_format");
    CHECK(format != nullptr && *format == "RGBA32", "manifest states texture requirement");
    const std::string* textures = document.capability("textures");
    CHECK(textures != nullptr && *textures == "true", "manifest states texture capability");
    std::printf("manifest: %u bytes, %u widgets\n", static_cast<unsigned>(std::strlen(manifest)), static_cast<unsigned>(document.widgets.size()));

    // 2. A host whose renderer cannot do RGBA32 must refuse the plugin and keep running.
    BeginContext();
    SetCaps("null", DISTIMGUI_TEXTURE_ALPHA8);
    const char* reason = nullptr;
    int32_t code = distimgui_loader_plugin_init(plugin, distimgui_host_services_instance(), &reason);
    CHECK(code == DISTIMGUI_PLUGIN_UNSUPPORTED, "plugin refuses a host without RGBA32");
    CHECK(reason != nullptr && std::strstr(reason, "RGBA32") != nullptr, "the refusal names the missing format");
    CHECK(distimgui_loader_plugin_info(plugin)->state == 2u, "refused plugin is marked disabled");
    std::printf("refused as expected: %s\n", reason != nullptr ? reason : "(no reason)");

    // The host still renders its own UI.
    int alive = 0;
    for (int frame = 0; frame < 3; frame++)
    {
        FrameBegin();
        if (ImGui::Button("still alive"))
        {
            alive++;
        }
        ImDrawData* draw_data = nullptr;
        FrameEnd(&draw_data);
    }
    CHECK(alive == 0, "host UI renders without the plugin");
    distimgui_loader_plugin_shutdown(plugin);
    EndContext();

    // 3. With a capable renderer the plugin starts and registers its tunnel tables.
    distimgui_host_services_set_render_caps(&queried);
    BeginContext();
    code = distimgui_loader_plugin_init(plugin, distimgui_host_services_instance(), &reason);
    CHECK(code == DISTIMGUI_PLUGIN_OK, reason != nullptr && reason[0] != '\0' ? reason : "plugin init");
    CHECK(distimgui_loader_plugin_info(plugin)->state == 1u, "initialised state");
    distimgui_signature signature = {};
    CHECK(distimgui_call_describe("acme", "Gauge", &signature) == DISTIMGUI_CALL_OK, "describe acme/Gauge");
    CHECK(signature.min_args == 1u && signature.max_args == 4u && signature.returns == 1u, "Gauge arity");
    CHECK(signature.kinds[0] == DISTIMGUI_ARG_STR && signature.kinds[1] == DISTIMGUI_ARG_FLOAT && signature.kinds[2] == DISTIMGUI_ARG_VEC2 &&
              signature.kinds[3] == DISTIMGUI_ARG_VEC4,
          "Gauge kinds");
    CHECK(distimgui_call_describe("acme", "TextureBadge", &signature) == DISTIMGUI_CALL_OK, "describe TextureBadge");
    CHECK(signature.min_args == 1u && signature.max_args == 3u, "TextureBadge arity");
    distimgui_loader_plugin_shutdown(plugin);
    EndContext();

    // 4. Parity: the tunnelled gauge equals the host's own gauge, vertex for vertex.
    int plugin_textures = 0;
    int plugin_vertices = 0;
    const uint32_t plugin_hash = RunPass(plugin, &DrawPluginGauge, &plugin_textures, &plugin_vertices);
    const uint32_t reference_hash = RunPass(plugin, &DrawReferenceGauge, nullptr, nullptr);
    std::printf("gauge: plugin %08x reference %08x\n", plugin_hash, reference_hash);
    CHECK(plugin_hash == reference_hash, "the isolated plugin draws the same gauge as the host");

    // 5. The plugin's own texture travels through the host's texture pipeline.
    int badge_textures = 0;
    int badge_vertices = 0;
    const uint32_t badge_hash = RunPass(plugin, &DrawPluginGaugeAndBadge, &badge_textures, &badge_vertices);
    std::printf("badge: textures %d (gauge-only %d), vertices %d (gauge-only %d), hash %08x\n",
                badge_textures,
                plugin_textures,
                badge_vertices,
                plugin_vertices,
                badge_hash);
    CHECK(badge_textures >= 2, "the user texture is in the frame's texture list");
    CHECK(badge_vertices > plugin_vertices, "the badge added geometry");

    distimgui_loader_plugin_close(plugin);
    distimgui_host_services_reset();

    if (g_failures != 0)
    {
        std::fprintf(stderr, "isolated plugin: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("isolated plugin: ok\n");
    return 0;
}
