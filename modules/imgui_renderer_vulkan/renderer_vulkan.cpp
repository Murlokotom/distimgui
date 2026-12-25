#include "imgui.h"

#include "backends/imgui_impl_vulkan.h"
#include "dist/distimgui_renderer.h"
#include "renderer/distimgui_renderer_caps.h"
#include "vulkan/distimgui_vulkan.h"

#include <cstdio>

/**
 * Vulkan renderer module (ADR 0016): a thin, typed layer over backends/imgui_impl_vulkan.cpp.
 *
 * The generic renderer entry points work where they can (`init`, `new_frame`, `shutdown`); drawing
 * needs a command buffer, so it has its own function. The generic `render_draw_data` reports that
 * instead of silently drawing nothing.
 */

namespace
{
ImGui_ImplVulkan_InitInfo MakeInitInfo(const distimgui_vulkan_init* parameters)
{
    ImGui_ImplVulkan_InitInfo info = {};
    info.ApiVersion = parameters->api_version;
    info.Instance = static_cast<VkInstance>(parameters->instance);
    info.PhysicalDevice = static_cast<VkPhysicalDevice>(parameters->physical_device);
    info.Device = static_cast<VkDevice>(parameters->device);
    info.QueueFamily = parameters->queue_family;
    info.Queue = static_cast<VkQueue>(parameters->queue);
    info.DescriptorPoolSize = parameters->descriptor_pool_size;
    info.DescriptorPool = static_cast<VkDescriptorPool>(parameters->descriptor_pool);
    info.PipelineCache = static_cast<VkPipelineCache>(parameters->pipeline_cache);
    info.MinImageCount = parameters->min_image_count != 0 ? parameters->min_image_count : 2u;
    info.ImageCount = parameters->image_count != 0 ? parameters->image_count : info.MinImageCount;
    info.PipelineInfoMain.RenderPass = static_cast<VkRenderPass>(parameters->render_pass);
    info.PipelineInfoMain.Subpass = parameters->subpass;
    info.PipelineInfoMain.MSAASamples = static_cast<VkSampleCountFlagBits>(parameters->msaa_samples != 0 ? parameters->msaa_samples : 1u);
    info.UseDynamicRendering = parameters->use_dynamic_rendering != 0;
    if (info.UseDynamicRendering)
    {
        // The display must have filled PipelineInfoMain.PipelineRenderingCreateInfo, which this
        // contract does not carry yet; dynamic rendering stays off until a caller needs it.
        info.UseDynamicRendering = false;
    }
    return info;
}
}  // namespace

extern "C" int distimgui_renderer_init(void* native_params)
{
    if (native_params == nullptr)
    {
        std::fprintf(stderr, "vulkan renderer: init parameters are required\n");
        return 1;
    }
    const distimgui_vulkan_init* parameters = static_cast<const distimgui_vulkan_init*>(native_params);
    if (parameters->instance == nullptr || parameters->physical_device == nullptr || parameters->device == nullptr || parameters->queue == nullptr)
    {
        std::fprintf(stderr, "vulkan renderer: instance, physical device, device and queue are required\n");
        return 2;
    }
    ImGui_ImplVulkan_InitInfo info = MakeInitInfo(parameters);
    return ImGui_ImplVulkan_Init(&info) ? 0 : 3;
}

extern "C" void distimgui_renderer_new_frame(void)
{
    ImGui_ImplVulkan_NewFrame();
}

extern "C" void distimgui_renderer_render_draw_data(ImDrawData* draw_data)
{
    (void)draw_data;
    std::fprintf(stderr, "vulkan renderer: drawing needs a command buffer; call distimgui_vulkan_render_draw_data()\n");
}

extern "C" void distimgui_renderer_shutdown(void)
{
    ImGui_ImplVulkan_Shutdown();
}

extern "C" void distimgui_vulkan_render_draw_data(void* draw_data, void* command_buffer)
{
    ImGui_ImplVulkan_RenderDrawData(static_cast<ImDrawData*>(draw_data), static_cast<VkCommandBuffer>(command_buffer));
}

extern "C" void distimgui_vulkan_set_min_image_count(uint32_t min_image_count)
{
    ImGui_ImplVulkan_SetMinImageCount(min_image_count);
}

#if !defined(DISTIMGUI_NO_RENDERER_CAPS)
extern "C" int distimgui_renderer_caps(distimgui_render_caps* out)
{
    if (out == nullptr)
    {
        return 1;
    }
    distimgui_render_caps caps = {};
    caps.struct_size = sizeof(caps);
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "vulkan");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    caps.native_texture_kind = DISTIMGUI_NATIVE_TEXTURE_VK_DESCRIPTOR;
    caps.flags = DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES;
    *out = caps;
    return 0;
}
#endif
