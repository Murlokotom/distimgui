// Display module (ADR 0010, ADR 0016): GLFW window + Vulkan instance, device, swap chain, render pass
// and the Vulkan renderer, all inside one binary. The application includes
// dist/distimgui_display.h and imgui.h, never vulkan.h or GLFW.

#include "imgui.h"

#include "backends/imgui_impl_vulkan.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_screenshot.h"
#include "vulkan/distimgui_vulkan.h"

#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>

struct distimgui_display
{
    bool open;
    bool viewports;
    bool should_close;
    bool screenshot_requested = false;
    std::string screenshot_path;
    std::vector<unsigned char> last_screenshot;
    int last_width = 0;
    int last_height = 0;
};

namespace
{
GLFWwindow* g_window = nullptr;
VkInstance g_instance = VK_NULL_HANDLE;
VkPhysicalDevice g_physical = VK_NULL_HANDLE;
VkDevice g_device = VK_NULL_HANDLE;
VkQueue g_queue = VK_NULL_HANDLE;
uint32_t g_queue_family = 0;
VkSurfaceKHR g_surface = VK_NULL_HANDLE;
ImGui_ImplVulkanH_Window g_main = {};
uint32_t g_min_image_count = 2;
ImGui_ImplVulkanH_Frame* g_frame = nullptr;
bool g_initialised = false;

const VkFormat kRequestedFormats[] = {VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_SRGB};
const VkPresentModeKHR kRequestedPresentModes[] = {VK_PRESENT_MODE_FIFO_KHR};

bool HasPresentSupport(VkPhysicalDevice device, uint32_t family)
{
    VkBool32 supported = VK_FALSE;
    vkGetPhysicalDeviceSurfaceSupportKHR(device, family, g_surface, &supported);
    return supported == VK_TRUE;
}

bool CreateInstance()
{
    uint32_t extension_count = 0;
    const char** extensions = glfwGetRequiredInstanceExtensions(&extension_count);
    if (extensions == nullptr || extension_count == 0)
    {
        std::fprintf(stderr, "vulkan display: GLFW reports no required instance extensions\n");
        return false;
    }

    VkApplicationInfo application = {};
    application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application.pApplicationName = "distributed_imgui";
    application.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    application.pEngineName = "distributed_imgui";
    application.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    application.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create_info.pApplicationInfo = &application;
    create_info.enabledExtensionCount = extension_count;
    create_info.ppEnabledExtensionNames = extensions;

    return vkCreateInstance(&create_info, nullptr, &g_instance) == VK_SUCCESS;
}

bool CreateDevice()
{
    uint32_t device_count = 0;
    if (vkEnumeratePhysicalDevices(g_instance, &device_count, nullptr) != VK_SUCCESS || device_count == 0)
    {
        std::fprintf(stderr, "vulkan display: no Vulkan device\n");
        return false;
    }

    VkPhysicalDevice devices[16] = {};
    if (device_count > 16)
    {
        device_count = 16;
    }
    if (vkEnumeratePhysicalDevices(g_instance, &device_count, devices) != VK_SUCCESS)
    {
        return false;
    }

    for (uint32_t index = 0; index < device_count && g_physical == VK_NULL_HANDLE; index++)
    {
        uint32_t family_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[index], &family_count, nullptr);
        VkQueueFamilyProperties families[32] = {};
        if (family_count > 32)
        {
            family_count = 32;
        }
        vkGetPhysicalDeviceQueueFamilyProperties(devices[index], &family_count, families);
        for (uint32_t family = 0; family < family_count; family++)
        {
            const bool graphics = (families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0;
            if (graphics && HasPresentSupport(devices[index], family))
            {
                g_physical = devices[index];
                g_queue_family = family;
                break;
            }
        }
    }
    if (g_physical == VK_NULL_HANDLE)
    {
        std::fprintf(stderr, "vulkan display: no device with a graphics+present queue\n");
        return false;
    }

    const float priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info = {};
    queue_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue_info.queueFamilyIndex = g_queue_family;
    queue_info.queueCount = 1;
    queue_info.pQueuePriorities = &priority;

    const char* extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkPhysicalDeviceFeatures features = {};

    VkDeviceCreateInfo create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    create_info.queueCreateInfoCount = 1;
    create_info.pQueueCreateInfos = &queue_info;
    create_info.enabledExtensionCount = 1;
    create_info.ppEnabledExtensionNames = extensions;
    create_info.pEnabledFeatures = &features;

    if (vkCreateDevice(g_physical, &create_info, nullptr, &g_device) != VK_SUCCESS)
    {
        return false;
    }
    vkGetDeviceQueue(g_device, g_queue_family, 0, &g_queue);
    return true;
}

bool CreateSwapChain(int width, int height)
{
    g_main.Surface = g_surface;
    g_main.SurfaceFormat = ImGui_ImplVulkanH_SelectSurfaceFormat(
        g_physical, g_surface, kRequestedFormats, static_cast<int>(sizeof(kRequestedFormats) / sizeof(VkFormat)), VK_COLOR_SPACE_SRGB_NONLINEAR_KHR);
    g_main.PresentMode = ImGui_ImplVulkanH_SelectPresentMode(
        g_physical, g_surface, kRequestedPresentModes, static_cast<int>(sizeof(kRequestedPresentModes) / sizeof(VkPresentModeKHR)));
    g_min_image_count = static_cast<uint32_t>(ImGui_ImplVulkanH_GetMinImageCountFromPresentMode(g_main.PresentMode));

    g_main.ClearValue.color.float32[0] = 0.08f;
    g_main.ClearValue.color.float32[1] = 0.08f;
    g_main.ClearValue.color.float32[2] = 0.10f;
    g_main.ClearValue.color.float32[3] = 1.0f;

    // The first allocation also creates the render pass the pipeline will use.
    ImGui_ImplVulkanH_CreateOrResizeWindow(g_instance, g_physical, g_device, &g_main, g_queue_family, nullptr, width, height, g_min_image_count, 0);
    return g_main.Swapchain != VK_NULL_HANDLE;
}

void RecreateSwapChain(int width, int height)
{
    if (width <= 0 || height <= 0)
    {
        return;
    }
    ImGui_ImplVulkanH_CreateOrResizeWindow(g_instance, g_physical, g_device, &g_main, g_queue_family, nullptr, width, height, g_min_image_count, 0);
    distimgui_vulkan_set_min_image_count(g_min_image_count);
}

void DestroyVulkan()
{
    if (g_device != VK_NULL_HANDLE)
    {
        vkDeviceWaitIdle(g_device);
        ImGui_ImplVulkanH_DestroyWindow(g_instance, g_device, &g_main, nullptr);
        g_main = ImGui_ImplVulkanH_Window();
    }
    if (g_surface != VK_NULL_HANDLE && g_instance != VK_NULL_HANDLE)
    {
        vkDestroySurfaceKHR(g_instance, g_surface, nullptr);
        g_surface = VK_NULL_HANDLE;
    }
    if (g_device != VK_NULL_HANDLE)
    {
        vkDestroyDevice(g_device, nullptr);
        g_device = VK_NULL_HANDLE;
    }
    if (g_instance != VK_NULL_HANDLE)
    {
        vkDestroyInstance(g_instance, nullptr);
        g_instance = VK_NULL_HANDLE;
    }
    g_physical = VK_NULL_HANDLE;
    g_queue = VK_NULL_HANDLE;
}

bool BeginFrame()
{
    void* handle = distimgui_platform_native_handle();
    g_window = static_cast<GLFWwindow*>(handle);

    int width = 0;
    int height = 0;
    distimgui_platform_get_framebuffer_size(&width, &height);
    if (width <= 0 || height <= 0)
    {
        return true;  // minimised: nothing to draw, keep the loop alive
    }
    if (g_main.Width != width || g_main.Height != height)
    {
        RecreateSwapChain(width, height);
    }
    // DisplaySize/DisplayFramebufferScale come from ImGui_ImplGlfw_NewFrame(); keep them in
    // logical window coordinates so mouse input and rendered widgets share one coordinate space.

    const ImGui_ImplVulkanH_FrameSemaphores& semaphores = g_main.FrameSemaphores[g_main.SemaphoreIndex];
    VkResult result =
        vkAcquireNextImageKHR(g_device, g_main.Swapchain, UINT64_MAX, semaphores.ImageAcquiredSemaphore, VK_NULL_HANDLE, &g_main.FrameIndex);
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        RecreateSwapChain(width, height);
        result = vkAcquireNextImageKHR(g_device, g_main.Swapchain, UINT64_MAX, semaphores.ImageAcquiredSemaphore, VK_NULL_HANDLE, &g_main.FrameIndex);
    }
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
    {
        std::fprintf(stderr, "vulkan display: acquire failed (%d)\n", static_cast<int>(result));
        return false;
    }

    g_frame = &g_main.Frames[g_main.FrameIndex];
    vkWaitForFences(g_device, 1, &g_frame->Fence, VK_TRUE, UINT64_MAX);
    vkResetFences(g_device, 1, &g_frame->Fence);
    vkResetCommandPool(g_device, g_frame->CommandPool, 0);

    VkCommandBufferBeginInfo begin_info = {};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(g_frame->CommandBuffer, &begin_info);

    VkRenderPassBeginInfo render_pass_info = {};
    render_pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    render_pass_info.renderPass = g_main.RenderPass;
    render_pass_info.framebuffer = g_frame->Framebuffer;
    render_pass_info.renderArea.extent.width = static_cast<uint32_t>(g_main.Width);
    render_pass_info.renderArea.extent.height = static_cast<uint32_t>(g_main.Height);
    render_pass_info.clearValueCount = 1;
    render_pass_info.pClearValues = &g_main.ClearValue;
    vkCmdBeginRenderPass(g_frame->CommandBuffer, &render_pass_info, VK_SUBPASS_CONTENTS_INLINE);
    return true;
}

uint32_t FindMemoryType(uint32_t type_filter, VkMemoryPropertyFlags properties)
{
    VkPhysicalDeviceMemoryProperties memory = {};
    vkGetPhysicalDeviceMemoryProperties(g_physical, &memory);
    for (uint32_t i = 0; i < memory.memoryTypeCount; i++)
    {
        if ((type_filter & (1u << i)) != 0u && (memory.memoryTypes[i].propertyFlags & properties) == properties)
        {
            return i;
        }
    }
    return 0;
}

void PresentFrame(distimgui_display* display)
{
    if (g_frame == nullptr)
    {
        return;
    }
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), g_frame->CommandBuffer);
    vkCmdEndRenderPass(g_frame->CommandBuffer);

    VkBuffer readback_buffer = VK_NULL_HANDLE;
    VkDeviceMemory readback_memory = VK_NULL_HANDLE;
    bool screenshot_copy = false;
    const int capture_width = g_main.Width;
    const int capture_height = g_main.Height;
    if (display != nullptr && display->screenshot_requested && capture_width > 0 && capture_height > 0)
    {
        const VkDeviceSize buffer_size = static_cast<VkDeviceSize>(capture_width) * static_cast<VkDeviceSize>(capture_height) * 4u;
        VkBufferCreateInfo buffer_info = {};
        buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer_info.size = buffer_size;
        buffer_info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (vkCreateBuffer(g_device, &buffer_info, nullptr, &readback_buffer) == VK_SUCCESS)
        {
            VkMemoryRequirements requirements = {};
            vkGetBufferMemoryRequirements(g_device, readback_buffer, &requirements);
            VkMemoryAllocateInfo allocation = {};
            allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocation.allocationSize = requirements.size;
            allocation.memoryTypeIndex =
                FindMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            if (vkAllocateMemory(g_device, &allocation, nullptr, &readback_memory) == VK_SUCCESS &&
                vkBindBufferMemory(g_device, readback_buffer, readback_memory, 0) == VK_SUCCESS)
            {
                VkImageMemoryBarrier barrier = {};
                barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                barrier.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
                barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.image = g_frame->Backbuffer;
                barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                barrier.subresourceRange.levelCount = 1;
                barrier.subresourceRange.layerCount = 1;
                barrier.srcAccessMask = 0;
                barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
                vkCmdPipelineBarrier(g_frame->CommandBuffer,
                                     VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                     VK_PIPELINE_STAGE_TRANSFER_BIT,
                                     0,
                                     0,
                                     nullptr,
                                     0,
                                     nullptr,
                                     1,
                                     &barrier);
                VkBufferImageCopy region = {};
                region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                region.imageSubresource.layerCount = 1;
                region.imageExtent.width = static_cast<uint32_t>(capture_width);
                region.imageExtent.height = static_cast<uint32_t>(capture_height);
                region.imageExtent.depth = 1;
                vkCmdCopyImageToBuffer(
                    g_frame->CommandBuffer, g_frame->Backbuffer, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback_buffer, 1, &region);
                barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
                barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
                barrier.dstAccessMask = 0;
                vkCmdPipelineBarrier(g_frame->CommandBuffer,
                                     VK_PIPELINE_STAGE_TRANSFER_BIT,
                                     VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                                     0,
                                     0,
                                     nullptr,
                                     0,
                                     nullptr,
                                     1,
                                     &barrier);
                screenshot_copy = true;
            }
        }
    }
    vkEndCommandBuffer(g_frame->CommandBuffer);

    const ImGui_ImplVulkanH_FrameSemaphores& semaphores = g_main.FrameSemaphores[g_main.SemaphoreIndex];
    VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit_info = {};
    submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit_info.waitSemaphoreCount = 1;
    submit_info.pWaitSemaphores = &semaphores.ImageAcquiredSemaphore;
    submit_info.pWaitDstStageMask = &wait_stage;
    submit_info.commandBufferCount = 1;
    submit_info.pCommandBuffers = &g_frame->CommandBuffer;
    submit_info.signalSemaphoreCount = 1;
    submit_info.pSignalSemaphores = &semaphores.RenderCompleteSemaphore;
    if (vkQueueSubmit(g_queue, 1, &submit_info, g_frame->Fence) != VK_SUCCESS)
    {
        std::fprintf(stderr, "vulkan display: submit failed\n");
        if (readback_buffer != VK_NULL_HANDLE)
        {
            vkDestroyBuffer(g_device, readback_buffer, nullptr);
        }
        if (readback_memory != VK_NULL_HANDLE)
        {
            vkFreeMemory(g_device, readback_memory, nullptr);
        }
        return;
    }

    if (display != nullptr && display->screenshot_requested)
    {
        if (screenshot_copy && readback_memory != VK_NULL_HANDLE && vkWaitForFences(g_device, 1, &g_frame->Fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS)
        {
            void* mapped = nullptr;
            if (vkMapMemory(g_device, readback_memory, 0, VK_WHOLE_SIZE, 0, &mapped) == VK_SUCCESS && mapped != nullptr)
            {
                const int width = capture_width;
                const int height = capture_height;
                display->last_screenshot.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
                const unsigned char* source = static_cast<const unsigned char*>(mapped);
                const bool bgra = g_main.SurfaceFormat.format == VK_FORMAT_B8G8R8A8_UNORM || g_main.SurfaceFormat.format == VK_FORMAT_B8G8R8A8_SRGB;
                if (bgra)
                {
                    for (std::size_t i = 0; i < static_cast<std::size_t>(width) * static_cast<std::size_t>(height); i++)
                    {
                        display->last_screenshot[i * 4u + 0u] = source[i * 4u + 2u];
                        display->last_screenshot[i * 4u + 1u] = source[i * 4u + 1u];
                        display->last_screenshot[i * 4u + 2u] = source[i * 4u + 0u];
                        display->last_screenshot[i * 4u + 3u] = source[i * 4u + 3u];
                    }
                }
                else
                {
                    std::memcpy(display->last_screenshot.data(), source, display->last_screenshot.size());
                }
                vkUnmapMemory(g_device, readback_memory);
                display->last_width = width;
                display->last_height = height;
                if (!display->screenshot_path.empty())
                {
                    distimgui_save_bmp_rgba(display->screenshot_path.c_str(), display->last_screenshot.data(), width, height);
                }
            }
        }
        display->screenshot_requested = false;
        display->screenshot_path.clear();
    }
    if (readback_buffer != VK_NULL_HANDLE)
    {
        vkDestroyBuffer(g_device, readback_buffer, nullptr);
    }
    if (readback_memory != VK_NULL_HANDLE)
    {
        vkFreeMemory(g_device, readback_memory, nullptr);
    }

    VkPresentInfoKHR present_info = {};
    present_info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present_info.waitSemaphoreCount = 1;
    present_info.pWaitSemaphores = &semaphores.RenderCompleteSemaphore;
    present_info.swapchainCount = 1;
    present_info.pSwapchains = &g_main.Swapchain;
    present_info.pImageIndices = &g_main.FrameIndex;

    const VkResult result = vkQueuePresentKHR(g_queue, &present_info);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
    {
        int width = 0;
        int height = 0;
        distimgui_platform_get_framebuffer_size(&width, &height);
        RecreateSwapChain(width, height);
    }
    g_main.SemaphoreIndex = (g_main.SemaphoreIndex + 1) % g_main.SemaphoreCount;
    g_frame = nullptr;
}
}  // namespace

extern "C" int distimgui_display_create(const distimgui_display_desc* description, distimgui_display** out_display)
{
    if (out_display == nullptr)
    {
        return 1;
    }
    *out_display = nullptr;
    if (g_initialised)
    {
        return 2;
    }

    const int width = description != nullptr && description->width > 0 ? description->width : 1280;
    const int height = description != nullptr && description->height > 0 ? description->height : 720;
    const distimgui_window_desc window = {
        width,
        height,
        description != nullptr ? description->title : "distributed_imgui",
        0, /* create_gl_context: Vulkan needs GLFW_NO_API */
        description != nullptr ? description->visible : 1,
    };
    if (distimgui_platform_window_create(&window) != 0)
    {
        std::fprintf(stderr, "vulkan display: the platform module could not create a window\n");
        return 3;
    }

    if (!CreateInstance())
    {
        distimgui_platform_window_destroy();
        return 4;
    }
    if (distimgui_platform_create_vulkan_surface(g_instance, reinterpret_cast<void**>(&g_surface)) != 0 || g_surface == VK_NULL_HANDLE)
    {
        std::fprintf(stderr, "vulkan display: the platform module could not create a surface\n");
        DestroyVulkan();
        distimgui_platform_window_destroy();
        return 5;
    }
    if (!CreateDevice() || !CreateSwapChain(width, height))
    {
        DestroyVulkan();
        distimgui_platform_window_destroy();
        return 6;
    }

    if (distimgui_platform_init(nullptr, 1) != 0)
    {
        DestroyVulkan();
        distimgui_platform_window_destroy();
        return 7;
    }

    distimgui_vulkan_init parameters = {};
    parameters.api_version = VK_API_VERSION_1_1;
    parameters.instance = g_instance;
    parameters.physical_device = g_physical;
    parameters.device = g_device;
    parameters.queue = g_queue;
    parameters.queue_family = g_queue_family;
    parameters.descriptor_pool_size = 8;
    parameters.min_image_count = g_min_image_count;
    parameters.image_count = g_main.ImageCount;
    parameters.render_pass = g_main.RenderPass;
    parameters.subpass = 0;
    parameters.msaa_samples = 1;
    if (distimgui_renderer_init(&parameters) != 0)
    {
        distimgui_platform_shutdown();
        DestroyVulkan();
        distimgui_platform_window_destroy();
        return 8;
    }

    ImGuiIO& io = ImGui::GetIO();
    if (description != nullptr && description->viewports != 0)
    {
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    }

    distimgui_display* display = new distimgui_display();
    display->open = true;
    display->viewports = description != nullptr && description->viewports != 0;
    display->should_close = false;
    g_initialised = true;
    *out_display = display;
    return 0;
}

extern "C" int distimgui_display_new_frame(distimgui_display* display)
{
    if (display == nullptr || !display->open)
    {
        return 1;
    }
    if (distimgui_platform_poll_events() != 0)
    {
        display->should_close = true;
        return 1;
    }

    distimgui_platform_new_frame();
    ImGui_ImplVulkan_NewFrame();
    if (!BeginFrame())
    {
        return 1;
    }
    return 0;
}

extern "C" void distimgui_display_present(distimgui_display* display)
{
    if (display == nullptr || !display->open)
    {
        return;
    }
    PresentFrame(display);
    if (display->viewports)
    {
        distimgui_platform_update_windows();
    }
}

extern "C" void distimgui_display_size(const distimgui_display* display, int* width, int* height)
{
    if (display == nullptr || !display->open)
    {
        if (width != nullptr)
        {
            *width = 0;
        }
        if (height != nullptr)
        {
            *height = 0;
        }
        return;
    }
    distimgui_platform_get_framebuffer_size(width, height);
}

extern "C" int distimgui_display_run(distimgui_display* display, distimgui_ui_frame frame, void* user)
{
    if (display == nullptr || !display->open)
    {
        return 1;
    }
    while (distimgui_display_new_frame(display) == 0)
    {
        ImGui::NewFrame();
        if (frame != nullptr)
        {
            frame(user);
        }
        ImGui::Render();
        distimgui_display_present(display);
    }
    return 0;
}

extern "C" void distimgui_display_destroy(distimgui_display* display)
{
    if (display == nullptr)
    {
        return;
    }
    if (display->open)
    {
        distimgui_renderer_shutdown();
        distimgui_platform_shutdown();
        if (g_device != VK_NULL_HANDLE)
        {
            vkDeviceWaitIdle(g_device);
        }
        DestroyVulkan();
        distimgui_platform_window_destroy();
        g_initialised = false;
    }
    delete display;
}

extern "C" int distimgui_display_set_fullscreen(distimgui_display* display, int fullscreen)
{
    if (display == nullptr || !display->open)
    {
        return 1;
    }
    return distimgui_platform_set_fullscreen(fullscreen != 0);
}

extern "C" int distimgui_display_is_fullscreen(const distimgui_display* display)
{
    if (display == nullptr || !display->open)
    {
        return 0;
    }
    return distimgui_platform_is_fullscreen();
}

extern "C" int distimgui_display_screenshot(distimgui_display* display, const char* path)
{
    if (display == nullptr || !display->open)
    {
        return 1;
    }
    display->screenshot_requested = true;
    display->screenshot_path = path != nullptr ? path : "";
    return 0;
}

extern "C" int distimgui_display_screenshot_rgba(const distimgui_display* display, unsigned char* rgba, int capacity, int* width, int* height)
{
    if (display == nullptr || display->last_screenshot.empty())
    {
        if (width != nullptr)
        {
            *width = 0;
        }
        if (height != nullptr)
        {
            *height = 0;
        }
        return 1;
    }
    if (width != nullptr)
    {
        *width = display->last_width;
    }
    if (height != nullptr)
    {
        *height = display->last_height;
    }
    const int required = static_cast<int>(display->last_screenshot.size());
    if (rgba == nullptr || capacity <= 0)
    {
        return 0;
    }
    if (capacity < required)
    {
        return 2;
    }
    std::memcpy(rgba, display->last_screenshot.data(), display->last_screenshot.size());
    return 0;
}
