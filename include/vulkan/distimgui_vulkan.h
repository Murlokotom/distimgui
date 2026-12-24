#pragma once

/**
 * Vulkan renderer contract (ADR 0016).
 *
 * This header lives outside include/dist on purpose: the generated facade forwards every function
 * declared in dist/, and these two are provided by the Vulkan renderer module (a plugin in V5), not
 * by the host runtime.
 *
 * The renderer is an ordinary `imgui_renderer_*` module: `distimgui_renderer_init(void*)` receives a
 * `distimgui_vulkan_init`. Vulkan differs from OpenGL and Direct3D 11 in one way that the generic
 * contract cannot express: drawing needs a command buffer that the caller owns. The display module
 * bundles the backend and calls `distimgui_vulkan_render_draw_data()`; an application that already
 * has its own swap-chain does the same.
 *
 * Every `void*` here is a Vulkan handle (`VkInstance`, `VkPhysicalDevice`, `VkDevice`, `VkQueue`,
 * `VkRenderPass`, `VkPipelineCache`). The header contains no Vulkan type, so an application can use
 * the display module without including `vulkan.h`.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct distimgui_vulkan_init
    {
        uint32_t api_version;      /* VK_API_VERSION_1_x, e.g. 1.1.0 = (1 << 22) | (1 << 12) */
        void* instance;            /* VkInstance */
        void* physical_device;     /* VkPhysicalDevice */
        void* device;              /* VkDevice */
        void* queue;               /* VkQueue */
        uint32_t queue_family;     /* graphics queue family index */
        uint32_t descriptor_pool_size; /* 0 = let the backend create its own pool */
        void* descriptor_pool;     /* VkDescriptorPool, used when descriptor_pool_size is 0 */
        void* pipeline_cache;      /* VkPipelineCache, optional */
        uint32_t min_image_count;  /* >= 2 */
        uint32_t image_count;      /* >= min_image_count */
        void* render_pass;         /* VkRenderPass the display uses for the swap chain */
        uint32_t subpass;
        uint32_t msaa_samples;     /* VkSampleCountFlagBits; 1 = no MSAA */
        const void* allocator;     /* const VkAllocationCallbacks*, optional */
        int use_dynamic_rendering; /* non-zero requires VK_KHR_dynamic_rendering and a null render pass */
    } distimgui_vulkan_init;

    /* Vulkan-specific drawing: the caller has begun a render pass on `command_buffer`. */
    void distimgui_vulkan_render_draw_data(void* draw_data, void* command_buffer);
    /* Call after a swap-chain recreation changed the image count. */
    void distimgui_vulkan_set_min_image_count(uint32_t min_image_count);

#ifdef __cplusplus
}
#endif
