// dist_imgui_test_host: variant-agnostic golden demo host (ADR 0002, doc/07-testing.md).
//
// Loads nothing dynamically on purpose: in the static composition (V3) the modules are linked in,
// and the same source is reused by the dynamic compositions later.

#include "imgui.h"

#include "dist/distimgui_demo.h"
#include "dist/distimgui_fonts.h"
#include "dist/distimgui_module.h"
#include "dist/distimgui_renderer_null.h"
#include "dyn/distimgui_dyn.h"
#include "sha256.h"

#if defined(DISTIMGUI_HOST_V5)
#include "v5/distimgui_v5.h"
#endif

#if defined(DISTIMGUI_HOST_DYNAMIC)
#include "distimgui_api_table.h"
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

extern "C" const distimgui_module_info* distimgui_info_imgui_core(void);
extern "C" const distimgui_module_info* distimgui_info_imgui_widgets(void);
extern "C" const distimgui_module_info* distimgui_info_imgui_demo(void);
extern "C" const distimgui_module_info* distimgui_info_imgui_renderer_null(void);

#if defined(DISTIMGUI_HOST_SINGLE_RUNTIME)
extern "C" const distimgui_module_info* distimgui_info_imgui_runtime(void);
#define DISTIMGUI_HOST_CORE_INFO distimgui_info_imgui_runtime
#define DISTIMGUI_HOST_WIDGETS_INFO distimgui_info_imgui_runtime
#else
#define DISTIMGUI_HOST_CORE_INFO distimgui_info_imgui_core
#define DISTIMGUI_HOST_WIDGETS_INFO distimgui_info_imgui_widgets
#endif

#if defined(DISTIMGUI_HOST_FONT_FREETYPE)
extern "C" const distimgui_module_info* distimgui_info_imgui_fonts_freetype(void);
#define DISTIMGUI_HOST_FONT_INFO distimgui_info_imgui_fonts_freetype
#else
extern "C" const distimgui_module_info* distimgui_info_imgui_fonts_stb(void);
#define DISTIMGUI_HOST_FONT_INFO distimgui_info_imgui_fonts_stb
#endif

namespace
{
constexpr float kDisplayWidth = 1280.0f;
constexpr float kDisplayHeight = 720.0f;

// Font loader actually installed by the font module, captured for the golden header.
std::string g_loader_name;

bool g_verbose = false;

struct Options
{
    std::string golden;
    int frames = 300;
    bool update_golden = false;
    bool check_abi = false;
    bool verbose = false;
    bool negative_abi = false;
};

void PrintUsage()
{
    std::printf("usage: dist_imgui_test_host [--golden <path>] [--frames N] [--update-golden]\n");
    std::printf("                              [--check-abi] [--verbose]\n");
}

bool ParseOptions(int argc, char** argv, Options& options)
{
    for (int i = 1; i < argc; i++)
    {
        const char* arg = argv[i];
        if (std::strcmp(arg, "--golden") == 0 && i + 1 < argc)
        {
            options.golden = argv[++i];
        }
        else if (std::strcmp(arg, "--frames") == 0 && i + 1 < argc)
        {
            options.frames = std::atoi(argv[++i]);
        }
        else if (std::strcmp(arg, "--update-golden") == 0)
        {
            options.update_golden = true;
        }
        else if (std::strcmp(arg, "--check-abi") == 0)
        {
            options.check_abi = true;
        }
        else if (std::strcmp(arg, "--verbose") == 0)
        {
            options.verbose = true;
            g_verbose = true;
        }
        else if (std::strcmp(arg, "--negative-abi") == 0)
        {
            options.negative_abi = true;
        }
        else if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0)
        {
            PrintUsage();
            return false;
        }
        else
        {
            std::fprintf(stderr, "unknown argument: %s\n", arg);
            PrintUsage();
            return false;
        }
    }
    return true;
}

// Raw texture IDs are pointers and therefore unstable across runs: the stable texture slot
// index is hashed instead. GetTexID() must not be called here: it asserts until the renderer
// has uploaded the texture (1.92+ texture system), and the hasher runs before any upload.
uint32_t TextureSlotIndex(ImDrawData* draw_data, const ImTextureRef& texture_ref)
{
    if (texture_ref._TexData == nullptr || draw_data->Textures == nullptr)
    {
        return 0xFFFFFFFFu;
    }

    for (int i = 0; i < draw_data->Textures->Size; i++)
    {
        if ((*draw_data->Textures)[i] == texture_ref._TexData)
        {
            return static_cast<uint32_t>(i);
        }
    }
    return 0xFFFFFFFFu;
}

// Texture payloads are part of the canonical form: the font atlas pixels are exactly where the
// two font modules differ, and geometry alone cannot see that difference (measured: 300/300
// identical frames with the built-in pixel font only).
void HashTextures(distimgui::Sha256& sha, ImDrawData* draw_data)
{
    const uint32_t texture_count = draw_data->Textures != nullptr ? static_cast<uint32_t>(draw_data->Textures->Size) : 0u;
    sha.Update(&texture_count, sizeof(texture_count));

    if (g_verbose)
    {
        std::fprintf(stderr, "[tex] count=%u\n", texture_count);
    }

    if (draw_data->Textures == nullptr)
    {
        return;
    }

    for (int i = 0; i < draw_data->Textures->Size; i++)
    {
        const ImTextureData* texture = (*draw_data->Textures)[i];
        const uint32_t status = static_cast<uint32_t>(texture->Status);
        const uint32_t format = static_cast<uint32_t>(texture->Format);
        const int32_t width = texture->Width;
        const int32_t height = texture->Height;
        const int32_t bytes_per_pixel = texture->BytesPerPixel;
        const uint32_t has_pixels = texture->Pixels != nullptr ? 1u : 0u;

        sha.Update(&status, sizeof(status));
        sha.Update(&format, sizeof(format));
        sha.Update(&width, sizeof(width));
        sha.Update(&height, sizeof(height));
        sha.Update(&bytes_per_pixel, sizeof(bytes_per_pixel));
        sha.Update(&has_pixels, sizeof(has_pixels));

        if (texture->Pixels != nullptr)
        {
            sha.Update(texture->Pixels, static_cast<size_t>(texture->GetSizeInBytes()));
        }

        if (g_verbose)
        {
            std::fprintf(stderr,
                         "[tex] %d status=%d %dx%d bpp=%d pixels=%s\n",
                         i,
                         static_cast<int>(texture->Status),
                         texture->Width,
                         texture->Height,
                         texture->BytesPerPixel,
                         texture->Pixels != nullptr ? "yes" : "no");
        }
    }
}

// Canonical serialization from doc/07-testing.md section 3.
// Raw texture IDs are pointers and therefore unstable across runs: the stable texture slot
// index is hashed instead.
void HashFrame(distimgui::Sha256& sha, ImDrawData* draw_data)
{
    HashTextures(sha, draw_data);

    const uint32_t list_count = static_cast<uint32_t>(draw_data->CmdListsCount);
    sha.Update(&list_count, sizeof(list_count));

    for (int list_index = 0; list_index < draw_data->CmdListsCount; list_index++)
    {
        const ImDrawList* list = draw_data->CmdLists[list_index];

        const uint32_t vertex_count = static_cast<uint32_t>(list->VtxBuffer.Size);
        const uint32_t index_count = static_cast<uint32_t>(list->IdxBuffer.Size);
        const uint32_t command_count = static_cast<uint32_t>(list->CmdBuffer.Size);
        sha.Update(&vertex_count, sizeof(vertex_count));
        sha.Update(&index_count, sizeof(index_count));
        sha.Update(&command_count, sizeof(command_count));

        for (int vertex_index = 0; vertex_index < list->VtxBuffer.Size; vertex_index++)
        {
            const ImDrawVert& vertex = list->VtxBuffer[vertex_index];
            const float pos_uv[4] = {vertex.pos.x, vertex.pos.y, vertex.uv.x, vertex.uv.y};
            sha.Update(pos_uv, sizeof(pos_uv));
            sha.Update(&vertex.col, sizeof(vertex.col));
        }

        for (int index_index = 0; index_index < list->IdxBuffer.Size; index_index++)
        {
            const uint16_t index = static_cast<uint16_t>(list->IdxBuffer[index_index]);
            sha.Update(&index, sizeof(index));
        }

        for (int command_index = 0; command_index < list->CmdBuffer.Size; command_index++)
        {
            const ImDrawCmd& command = list->CmdBuffer[command_index];
            const float clip[4] = {command.ClipRect.x, command.ClipRect.y, command.ClipRect.z, command.ClipRect.w};
            const uint32_t texture_slot = TextureSlotIndex(draw_data, command.TexRef);
            const uint32_t has_callback = command.UserCallback != nullptr ? 1u : 0u;

            sha.Update(&command.ElemCount, sizeof(command.ElemCount));
            sha.Update(clip, sizeof(clip));
            sha.Update(&texture_slot, sizeof(texture_slot));
            sha.Update(&command.VtxOffset, sizeof(command.VtxOffset));
            sha.Update(&command.IdxOffset, sizeof(command.IdxOffset));
            sha.Update(&has_callback, sizeof(has_callback));
        }
    }
}

void ScriptInput(int frame)
{
    ImGuiIO& io = ImGui::GetIO();

    const int step = frame * 7;
    const float mouse_x = 80.0f + static_cast<float>(step % 900);
    const float mouse_y = 80.0f + static_cast<float>((frame * 3) % 500);
    io.AddMousePosEvent(mouse_x, mouse_y);

    if (frame == 10)
    {
        io.AddMouseButtonEvent(0, true);
    }
    if (frame == 14)
    {
        io.AddMouseButtonEvent(0, false);
    }
    if (frame == 40)
    {
        io.AddKeyEvent(ImGuiKey_A, true);
    }
    if (frame == 42)
    {
        io.AddKeyEvent(ImGuiKey_A, false);
    }
    if (frame == 60)
    {
        io.AddInputCharactersUTF8("golden");
    }
}

int CheckAbi()
{
#if defined(DISTIMGUI_HOST_NO_MODULE_INFO)
    std::printf("abi_version: %u\n", distimgui_abi_version());
    std::printf("profile    : %s\n", distimgui_build_profile());
    std::printf("hash       : %s\n", distimgui_abi_hash());
#if defined(DISTIMGUI_HOST_DYNAMIC)
    std::printf("facade     : %u entries (expected abi %s)\n", distimgui_api_count(), DISTIMGUI_FACADE_ABI_HASH);
#endif
    return 0;
#else
    const distimgui_module_info* modules[] = {
        DISTIMGUI_HOST_CORE_INFO(),
        DISTIMGUI_HOST_WIDGETS_INFO(),
        distimgui_info_imgui_demo(),
        distimgui_info_imgui_renderer_null(),
        DISTIMGUI_HOST_FONT_INFO(),
    };

    const char* reference = modules[0]->abi_hash;
    int status = 0;

    std::printf("abi_version: %u\n", distimgui_abi_version());
    std::printf("profile    : %s\n", distimgui_build_profile());
    for (const distimgui_module_info* info : modules)
    {
        const bool matches = std::strcmp(info->abi_hash, reference) == 0;
        std::printf("%-32s %-10s %-10u %s %s\n", info->module_id, info->module_version, info->built_imgui_version, info->abi_hash, matches ? "ok" : "MISMATCH");
        if (!matches)
        {
            status = 1;
        }
    }
    return status;
#endif
}

std::vector<std::string> RunFrames(int frames)
{
    std::vector<std::string> frame_hashes;
    frame_hashes.reserve(static_cast<size_t>(frames));

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "font module failed to install its rasterizer\n");
        std::exit(3);
    }

    // Proves that the module under test really installed its own rasterizer and did not silently
    // fall back to the core default.
    const char* loader_name = io.Fonts->FontLoaderName;
    const size_t expected_length = std::strlen(DISTIMGUI_HOST_EXPECT_LOADER);
    if (loader_name == nullptr || std::strncmp(loader_name, DISTIMGUI_HOST_EXPECT_LOADER, expected_length) != 0)
    {
        std::fprintf(stderr,
                     "font loader mismatch: expected '%s*', got '%s'\n",
                     DISTIMGUI_HOST_EXPECT_LOADER,
                     loader_name != nullptr ? loader_name : "(null)");
        std::exit(6);
    }
    g_loader_name = loader_name;

    // A single explicit scalable face. The built-in AddFontDefault() is deliberately not used:
    // with a custom loader installed, its vector-font heuristic asserts
    // (imgui.cpp:11914 "AddFontDefault() font selection heuristic parameters changed").
    ImFont* scalable_font = io.Fonts->AddFontFromFileTTF(DISTIMGUI_TEST_FONT_PATH, 22.0f);
    if (scalable_font == nullptr)
    {
        std::fprintf(stderr, "cannot load test font: %s\n", DISTIMGUI_TEST_FONT_PATH);
        std::exit(7);
    }
    io.FontDefault = scalable_font;

    if (distimgui_null_init() != 0)
    {
        std::fprintf(stderr, "null backend init failed\n");
        std::exit(8);
    }

    distimgui::Sha256 aggregate;

    for (int frame = 0; frame < frames; frame++)
    {
        ScriptInput(frame);

        distimgui_null_new_frame();
        io.DisplaySize = ImVec2(kDisplayWidth, kDisplayHeight);

        ImGui::NewFrame();
        distimgui_demo_show_window();
        ImGui::Render();

        ImDrawData* draw_data = ImGui::GetDrawData();
        if (draw_data == nullptr)
        {
            std::fprintf(stderr, "frame %d produced no draw data\n", frame);
            std::exit(4);
        }

        distimgui::Sha256 frame_sha;
        HashFrame(frame_sha, draw_data);
        const std::array<uint8_t, 32> digest = frame_sha.Final();

        char line[80];
        std::snprintf(line, sizeof(line), "%08d %s", frame, distimgui::Sha256::Hex(digest).c_str());
        frame_hashes.emplace_back(line);
        aggregate.Update(digest.data(), digest.size());

        // Exercise the renderer path (texture status handling) exactly as a real backend would,
        // after the frame has been hashed.
        distimgui_null_render_draw_data(draw_data);

        if (g_verbose && frame == 0)
        {
            std::fprintf(stderr,
                         "[font] fonts=%d loader=%s\n",
                         io.Fonts->Fonts.Size,
                         io.Fonts->FontLoaderName != nullptr ? io.Fonts->FontLoaderName : "(null)");
        }
    }

    const std::string aggregate_hex = distimgui::Sha256::Hex(aggregate.Final());
    frame_hashes.push_back("aggregate " + aggregate_hex);

    distimgui_null_shutdown();
    ImGui::DestroyContext();
    return frame_hashes;
}

std::string GoldenHeader(int frames)
{
    char buffer[512];
    std::snprintf(buffer,
                  sizeof(buffer),
                  "# distimgui golden demo\n"
                  "# module=%s rasterizer=%s loader=%s\n"
                  "# abi=%s\n"
                  "# frames=%d size=%.0fx%.0f delta=1/60\n",
                  distimgui_fonts_module(),
                  distimgui_fonts_rasterizer(),
                  g_loader_name.c_str(),
                  distimgui_abi_hash(),
                  frames,
                  kDisplayWidth,
                  kDisplayHeight);
    return std::string(buffer);
}

bool WriteGolden(const std::string& path, int frames, const std::vector<std::string>& lines)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr)
    {
        std::fprintf(stderr, "cannot write golden file: %s\n", path.c_str());
        return false;
    }
    const std::string header = GoldenHeader(frames);
    std::fwrite(header.data(), 1, header.size(), file);
    for (const std::string& line : lines)
    {
        std::fwrite(line.data(), 1, line.size(), file);
        std::fwrite("\n", 1, 1, file);
    }
    std::fclose(file);
    std::printf("golden updated: %s (%d frames)\n", path.c_str(), frames);
    return true;
}

std::vector<std::string> ReadDataLines(const std::string& path, bool& ok)
{
    std::vector<std::string> lines;
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr)
    {
        ok = false;
        return lines;
    }

    char buffer[512];
    while (std::fgets(buffer, sizeof(buffer), file) != nullptr)
    {
        std::string line(buffer);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
        {
            line.pop_back();
        }
        if (!line.empty() && line.front() != '#')
        {
            lines.push_back(line);
        }
    }
    std::fclose(file);
    ok = true;
    return lines;
}

int CompareWithGolden(const std::string& path, const std::vector<std::string>& actual)
{
    bool ok = false;
    const std::vector<std::string> expected = ReadDataLines(path, ok);
    if (!ok)
    {
        std::fprintf(stderr, "cannot read golden file: %s\n", path.c_str());
        std::fprintf(stderr, "run with --update-golden to create it\n");
        return 2;
    }

    if (expected.size() != actual.size())
    {
        std::fprintf(stderr, "golden size mismatch: expected %zu lines, got %zu\n", expected.size(), actual.size());
        return 1;
    }

    for (size_t i = 0; i < actual.size(); i++)
    {
        if (expected[i] != actual[i])
        {
            std::fprintf(stderr, "mismatch at line %zu\n  expected: %s\n  actual  : %s\n", i, expected[i].c_str(), actual[i].c_str());
            return 1;
        }
    }

    std::printf("golden ok: %s (%zu lines)\n", path.c_str(), actual.size());
    return 0;
}
}  // namespace

int main(int argc, char** argv)
{
    if (!distimgui::Sha256::SelfTest())
    {
        std::fprintf(stderr, "SHA-256 self-test failed\n");
        return 5;
    }

    Options options;
    if (!ParseOptions(argc, argv, options))
    {
        return 2;
    }

#if defined(DISTIMGUI_HOST_DYNAMIC)
    if (options.negative_abi)
    {
        // Proves that a mismatched library is refused, not silently used.
        const char* bogus = "0000000000000000000000000000000000000000000000000000000000000000";
        const int status = distimgui_dynamic_load_expected(nullptr, bogus);
        if (status == 5)
        {
            std::printf("negative abi ok: mismatch refused (status %d)\n", status);
            return 0;
        }
        std::fprintf(stderr, "negative abi FAILED: expected refusal (5), got %d\n", status);
        return 1;
    }

    // Nothing else may touch Dear ImGui before the library is loaded and the ABI is verified.
    if (distimgui_dynamic_load(nullptr) != 0)
    {
        std::fprintf(stderr, "distimgui: dynamic load failed\n");
        return 9;
    }
#endif

#if defined(DISTIMGUI_HOST_V5)
    // The runtime is linked into this executable; the plugins are resolved here.
    if (distimgui_v5_load(nullptr) != 0)
    {
        std::fprintf(stderr, "distimgui: V5 plugin load failed\n");
        return 10;
    }
#endif

    if (options.check_abi)
    {
        return CheckAbi();
    }

    const std::vector<std::string> hashes = RunFrames(options.frames);

    if (options.golden.empty())
    {
        for (const std::string& line : hashes)
        {
            std::printf("%s\n", line.c_str());
        }
        return 0;
    }

    if (options.update_golden)
    {
        return WriteGolden(options.golden, options.frames, hashes) ? 0 : 2;
    }

    return CompareWithGolden(options.golden, hashes);
}
