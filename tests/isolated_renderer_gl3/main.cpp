// Host side of the isolated GL3 renderer test (ADR 0018, stage C-2).
//
// The same frame is rendered twice into the same hidden GLFW window: once by the in-tree
// imgui_renderer_gl3 and once by the isolated plugin (no Dear ImGui header, own GL loader and
// shader), loaded with dist_imgui_loader. The framebuffers must be identical pixel for pixel.

#include "imgui.h"

#include "dist/distimgui_renderer.h"
#include "host/distimgui_draw_data.h"
#include "host/distimgui_host_services.h"
#include "host/distimgui_renderer_plugin.h"
#include "loader/distimgui_loader.h"

#include <GL/gl.h>
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstring>
#include <vector>

#ifndef GL_PACK_ALIGNMENT
#define GL_PACK_ALIGNMENT 0x0D05
#endif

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

const int kWidth = 320;
const int kHeight = 240;
int g_framebuffer_width = 0;
int g_framebuffer_height = 0;

void SetCaps()
{
    distimgui_render_caps caps = {};
    caps.struct_size = sizeof(caps);
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "opengl3");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    distimgui_host_services_set_render_caps(&caps);
}

distimgui_texture_id CreateBadgeTexture()
{
    unsigned char pixels[4 * 4 * 4];
    for (int i = 0; i < 4 * 4; i++)
    {
        pixels[i * 4 + 0] = 220;
        pixels[i * 4 + 1] = 120;
        pixels[i * 4 + 2] = 40;
        pixels[i * 4 + 3] = 255;
    }
    distimgui_texture_desc desc = {};
    desc.struct_size = sizeof(desc);
    desc.width = 4;
    desc.height = 4;
    desc.format = DISTIMGUI_TEXTURE_RGBA32;
    desc.pixels = pixels;
    desc.pixels_size = sizeof(pixels);
    distimgui_texture_id id = 0;
    const distimgui_host_services* services = distimgui_host_services_instance();
    CHECK(services->texture_create(services->user, &desc, &id) == 0 && id != 0, "badge texture created");
    return id;
}

void DrawUi(distimgui_texture_id texture)
{
    const distimgui_host_services* services = distimgui_host_services_instance();
    ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(280.0f, 200.0f), ImGuiCond_Always);
    ImGui::NewFrame();
    ImGui::Begin("isolated gl3");
    ImGui::TextUnformatted("isolated gl3 renderer");
    ImGui::Button("button");
    // A translucent rectangle exercises blending; the image exercises the user texture path.
    services->draw_rect_filled(services->user, 20.0f, 90.0f, 120.0f, 140.0f, 0x8040C0FFu, 4.0f);
    services->draw_image(services->user, texture, 140.0f, 90.0f, 240.0f, 150.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
    ImGui::End();
    ImGui::Render();
}

void ClearTarget()
{
    glViewport(0, 0, g_framebuffer_width, g_framebuffer_height);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.07f, 0.08f, 0.09f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glFinish();
}

std::vector<unsigned char> ReadTarget()
{
    std::vector<unsigned char> pixels(static_cast<size_t>(g_framebuffer_width) * g_framebuffer_height * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glFinish();
    glReadPixels(0, 0, g_framebuffer_width, g_framebuffer_height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    return pixels;
}

void BeginContext()
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(static_cast<float>(kWidth), static_cast<float>(kHeight));
    io.DeltaTime = 1.0f / 60.0f;
    io.Fonts->AddFontDefault();
    io.AddMousePosEvent(-3.402823466e+38F, -3.402823466e+38F);
}

uint32_t RunInTree()
{
    BeginContext();
    CHECK(distimgui_renderer_init(nullptr) == 0, "in-tree renderer init");
    const distimgui_texture_id texture = CreateBadgeTexture();
    for (int frame = 0; frame < 6; frame++)
    {
        distimgui_renderer_new_frame();
        DrawUi(texture);
        ClearTarget();
        distimgui_renderer_render_draw_data(ImGui::GetDrawData());
        glFinish();
    }
    const std::vector<unsigned char> pixels = ReadTarget();
    distimgui_renderer_shutdown();
    distimgui_host_services_reset();
    ImGui::DestroyContext();

    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < pixels.size(); i++)
    {
        hash = (hash ^ pixels[i]) * 16777619u;
    }
    return hash;
}

void MarkTexturesProcessed()
{
    const ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    for (int i = 0; i < platform_io.Textures.Size; i++)
    {
        ImTextureData* tex = platform_io.Textures[i];
        if (tex == nullptr)
        {
            continue;
        }
        if (tex->Status == ImTextureStatus_WantCreate || tex->Status == ImTextureStatus_WantUpdates)
        {
            tex->SetStatus(ImTextureStatus_OK);
        }
        else if (tex->Status == ImTextureStatus_WantDestroy)
        {
            tex->SetTexID(ImTextureID_Invalid);
            tex->SetStatus(ImTextureStatus_Destroyed);
        }
    }
}

uint32_t RunPlugin(const char* plugin_path)
{
    distimgui_renderer_plugin_handle* renderer = distimgui_loader_renderer_plugin_open(plugin_path);
    CHECK(renderer != nullptr, distimgui_loader_error());
    if (renderer == nullptr)
    {
        std::fprintf(stderr, "cannot open %s: %s\n", plugin_path, distimgui_loader_error());
        return 0;
    }
    const char* manifest = distimgui_loader_renderer_plugin_manifest(renderer);
    CHECK(manifest != nullptr && std::strstr(manifest, "acme.renderer.gl3") != nullptr, "renderer manifest");

    BeginContext();
    // An isolated renderer cannot touch ImGui; the application announces that the renderer handles
    // the texture system (the same flag a linked backend sets in its Init).
    ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    const char* reason = nullptr;
    const int32_t code = distimgui_loader_renderer_plugin_init(renderer, distimgui_host_services_instance(), nullptr, &reason);
    CHECK(code == DISTIMGUI_PLUGIN_OK, reason != nullptr && reason[0] != '\0' ? reason : "plugin renderer init");
    const distimgui_texture_id texture = CreateBadgeTexture();
    for (int frame = 0; frame < 6; frame++)
    {
        distimgui_loader_renderer_plugin_new_frame(renderer);
        DrawUi(texture);
        distimgui_draw_data mirror = {};
        mirror.struct_size = sizeof(mirror);
        CHECK(distimgui_host_services_capture_frame(&mirror) == 0, "capture frame");
        ClearTarget();
        distimgui_loader_renderer_plugin_render_draw_data(renderer, &mirror);
        MarkTexturesProcessed();
        glFinish();
    }
    const std::vector<unsigned char> pixels = ReadTarget();
    distimgui_loader_renderer_plugin_close(renderer);
    distimgui_host_services_reset();
    ImGui::DestroyContext();

    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < pixels.size(); i++)
    {
        hash = (hash ^ pixels[i]) * 16777619u;
    }
    return hash;
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: isolated_renderer_gl3_test <renderer-plugin>\n");
        return 2;
    }
    if (glfwInit() == GLFW_FALSE)
    {
        std::fprintf(stderr, "glfwInit failed\n");
        return 2;
    }
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(kWidth, kHeight, "isolated gl3", nullptr, nullptr);
    if (window == nullptr)
    {
        std::fprintf(stderr, "cannot create the hidden GL window\n");
        glfwTerminate();
        return 2;
    }
    glfwMakeContextCurrent(window);
    glfwGetFramebufferSize(window, &g_framebuffer_width, &g_framebuffer_height);
    SetCaps();

    const uint32_t in_tree = RunInTree();
    const uint32_t plugin = RunPlugin(argv[1]);
    std::printf("framebuffer %dx%d: in-tree %08x plugin %08x\n", g_framebuffer_width, g_framebuffer_height, in_tree, plugin);
    CHECK(in_tree != 0u && plugin != 0u, "both passes rendered");
    CHECK(in_tree == plugin, "the isolated GL3 renderer draws the same pixels as the in-tree one");

    glfwDestroyWindow(window);
    glfwTerminate();

    if (g_failures != 0)
    {
        std::fprintf(stderr, "isolated gl3 renderer: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("isolated gl3 renderer: ok\n");
    return 0;
}
