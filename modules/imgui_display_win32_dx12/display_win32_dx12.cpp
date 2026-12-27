// Display module: Win32 window + Direct3D 12 device, swap chain, platform backend and renderer in
// one binary. The application sees only dist/distimgui_display.h (ADR 0010).

#include "imgui.h"

#include "backends/imgui_impl_win32.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_renderer_dx12.h"
#include "dist/distimgui_screenshot.h"

#include <d3d12.h>
#include <dxgi1_4.h>
#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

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
const UINT kNumFramesInFlight = 2;
const UINT kNumBackBuffers = 2;
const UINT kSrvHeapSize = 128;

struct FrameContext
{
    ID3D12CommandAllocator* allocator = nullptr;
    UINT64 fence_value = 0;
};

HWND g_hwnd = nullptr;
ID3D12Device* g_device = nullptr;
ID3D12CommandQueue* g_queue = nullptr;
IDXGISwapChain3* g_swap_chain = nullptr;
ID3D12DescriptorHeap* g_rtv_heap = nullptr;
ID3D12DescriptorHeap* g_srv_heap = nullptr;
ID3D12GraphicsCommandList* g_command_list = nullptr;
ID3D12Fence* g_fence = nullptr;
HANDLE g_fence_event = nullptr;
UINT64 g_fence_last_value = 0;
UINT g_frame_index = 0;
UINT g_rtv_increment = 0;
FrameContext g_frame_contexts[kNumFramesInFlight] = {};
ID3D12Resource* g_render_targets[kNumBackBuffers] = {};
D3D12_CPU_DESCRIPTOR_HANDLE g_rtv_handles[kNumBackBuffers] = {};
int g_back_width = 0;
int g_back_height = 0;
bool g_initialised = false;
bool g_destroying_window = false;
bool g_device_lost = false;

template <typename T> void SafeRelease(T*& object)
{
    if (object != nullptr)
    {
        object->Release();
        object = nullptr;
    }
}

LRESULT WINAPI WndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (distimgui_platform_handle_message(hwnd, message, static_cast<uintptr_t>(wparam), static_cast<intptr_t>(lparam)) != 0)
    {
        return 1;
    }

    switch (message)
    {
        case WM_SYSCOMMAND:
            if ((wparam & 0xFFF0) == SC_KEYMENU)
            {
                return 0;
            }
            break;
        case WM_DESTROY:
            if (!g_destroying_window)
            {
                PostQuitMessage(0);
            }
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

void ClientSize(int* width, int* height)
{
    RECT client = {};
    if (g_hwnd != nullptr && GetClientRect(g_hwnd, &client) != 0)
    {
        *width = client.right - client.left;
        *height = client.bottom - client.top;
    }
    else
    {
        *width = 0;
        *height = 0;
    }
}

void ResourceBarrier(ID3D12GraphicsCommandList* command_list, ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
{
    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    command_list->ResourceBarrier(1, &barrier);
}

bool WaitForFenceValue(UINT64 value)
{
    if (g_fence == nullptr || value == 0)
    {
        return true;
    }
    if (g_fence->GetCompletedValue() >= value)
    {
        return true;
    }
    if (FAILED(g_fence->SetEventOnCompletion(value, g_fence_event)))
    {
        g_device_lost = true;
        return false;
    }
    const DWORD result = WaitForSingleObject(g_fence_event, 5000);
    if (result != WAIT_OBJECT_0)
    {
        g_device_lost = true;
        return false;
    }
    return true;
}

bool WaitForAllFrames()
{
    if (g_queue == nullptr || g_fence == nullptr)
    {
        return true;
    }
    const UINT64 value = ++g_fence_last_value;
    if (FAILED(g_queue->Signal(g_fence, value)))
    {
        g_device_lost = true;
        return false;
    }
    return WaitForFenceValue(value);
}

FrameContext* WaitForNextFrameContext()
{
    FrameContext& context = g_frame_contexts[g_frame_index];
    if (context.fence_value != 0)
    {
        if (!WaitForFenceValue(context.fence_value))
        {
            return nullptr;
        }
        context.fence_value = 0;
    }
    return &context;
}

void ReleaseRenderTargets()
{
    for (UINT i = 0; i < kNumBackBuffers; i++)
    {
        SafeRelease(g_render_targets[i]);
    }
}

bool CreateRenderTargets()
{
    g_rtv_increment = g_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    D3D12_CPU_DESCRIPTOR_HANDLE handle = g_rtv_heap->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < kNumBackBuffers; i++)
    {
        if (FAILED(g_swap_chain->GetBuffer(i, IID_PPV_ARGS(&g_render_targets[i]))) || g_render_targets[i] == nullptr)
        {
            ReleaseRenderTargets();
            return false;
        }
        g_rtv_handles[i] = handle;
        g_device->CreateRenderTargetView(g_render_targets[i], nullptr, g_rtv_handles[i]);
        handle.ptr += g_rtv_increment;
    }
    return true;
}

bool ResizeSwapChain(int width, int height)
{
    if (g_swap_chain == nullptr || width <= 0 || height <= 0)
    {
        return false;
    }
    if (width == g_back_width && height == g_back_height && g_render_targets[0] != nullptr)
    {
        return true;
    }
    if (!WaitForAllFrames())
    {
        return false;
    }
    ReleaseRenderTargets();
    if (FAILED(g_swap_chain->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_UNKNOWN, 0)))
    {
        return false;
    }
    if (!CreateRenderTargets())
    {
        return false;
    }
    g_back_width = width;
    g_back_height = height;
    return true;
}

bool CreateDeviceD3D()
{
    IDXGIFactory4* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) || factory == nullptr)
    {
        return false;
    }

    HRESULT device_result = D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&g_device));
    if (FAILED(device_result) || g_device == nullptr)
    {
        IDXGIAdapter* warp = nullptr;
        if (SUCCEEDED(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp))) && warp != nullptr)
        {
            device_result = D3D12CreateDevice(warp, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&g_device));
            warp->Release();
        }
    }
    if (FAILED(device_result) || g_device == nullptr)
    {
        factory->Release();
        return false;
    }

    D3D12_COMMAND_QUEUE_DESC queue_desc = {};
    queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    queue_desc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
    if (FAILED(g_device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&g_queue))) || g_queue == nullptr)
    {
        factory->Release();
        return false;
    }

    D3D12_DESCRIPTOR_HEAP_DESC rtv_desc = {};
    rtv_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtv_desc.NumDescriptors = kNumBackBuffers;
    rtv_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    if (FAILED(g_device->CreateDescriptorHeap(&rtv_desc, IID_PPV_ARGS(&g_rtv_heap))) || g_rtv_heap == nullptr)
    {
        factory->Release();
        return false;
    }

    D3D12_DESCRIPTOR_HEAP_DESC srv_desc = {};
    srv_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srv_desc.NumDescriptors = kSrvHeapSize;
    srv_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (FAILED(g_device->CreateDescriptorHeap(&srv_desc, IID_PPV_ARGS(&g_srv_heap))) || g_srv_heap == nullptr)
    {
        factory->Release();
        return false;
    }

    if (FAILED(g_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence))) || g_fence == nullptr)
    {
        factory->Release();
        return false;
    }
    g_fence_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (g_fence_event == nullptr)
    {
        factory->Release();
        return false;
    }
    g_fence_last_value = 0;

    for (UINT i = 0; i < kNumFramesInFlight; i++)
    {
        g_frame_contexts[i].fence_value = 0;
        if (FAILED(g_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_frame_contexts[i].allocator))) ||
            g_frame_contexts[i].allocator == nullptr)
        {
            factory->Release();
            return false;
        }
    }
    if (FAILED(
            g_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_frame_contexts[0].allocator, nullptr, IID_PPV_ARGS(&g_command_list))) ||
        g_command_list == nullptr)
    {
        factory->Release();
        return false;
    }
    g_command_list->Close();

    int width = 0;
    int height = 0;
    ClientSize(&width, &height);
    width = width > 0 ? width : 1280;
    height = height > 0 ? height : 720;

    DXGI_SWAP_CHAIN_DESC1 swap_desc = {};
    swap_desc.BufferCount = kNumBackBuffers;
    swap_desc.Width = static_cast<UINT>(width);
    swap_desc.Height = static_cast<UINT>(height);
    swap_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swap_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_desc.SampleDesc.Count = 1;
    swap_desc.SampleDesc.Quality = 0;
    swap_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    swap_desc.Scaling = DXGI_SCALING_STRETCH;
    swap_desc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;

    IDXGISwapChain1* swap_chain1 = nullptr;
    const HRESULT swap_result = factory->CreateSwapChainForHwnd(g_queue, g_hwnd, &swap_desc, nullptr, nullptr, &swap_chain1);
    if (FAILED(swap_result) || swap_chain1 == nullptr)
    {
        factory->Release();
        return false;
    }
    factory->MakeWindowAssociation(g_hwnd, DXGI_MWA_NO_ALT_ENTER);
    const HRESULT query_result = swap_chain1->QueryInterface(IID_PPV_ARGS(&g_swap_chain));
    swap_chain1->Release();
    factory->Release();
    if (FAILED(query_result) || g_swap_chain == nullptr)
    {
        return false;
    }

    if (!CreateRenderTargets())
    {
        return false;
    }
    g_back_width = width;
    g_back_height = height;
    g_frame_index = 0;
    return true;
}

void DestroyDeviceD3D()
{
    WaitForAllFrames();
    ReleaseRenderTargets();
    SafeRelease(g_command_list);
    for (UINT i = 0; i < kNumFramesInFlight; i++)
    {
        SafeRelease(g_frame_contexts[i].allocator);
        g_frame_contexts[i].fence_value = 0;
    }
    SafeRelease(g_swap_chain);
    SafeRelease(g_rtv_heap);
    SafeRelease(g_srv_heap);
    SafeRelease(g_fence);
    if (g_fence_event != nullptr)
    {
        CloseHandle(g_fence_event);
        g_fence_event = nullptr;
    }
    SafeRelease(g_queue);
    SafeRelease(g_device);
    g_back_width = 0;
    g_back_height = 0;
    g_fence_last_value = 0;
    g_frame_index = 0;
    g_device_lost = false;
}

bool CreateWindowAndDevice(const distimgui_display_desc* description)
{
    ImGui_ImplWin32_EnableDpiAwareness();

    WNDCLASSEXW window_class = {};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_CLASSDC;
    window_class.lpfnWndProc = WndProc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.lpszClassName = L"distimgui_display_dx12";
    if (RegisterClassExW(&window_class) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        return false;
    }

    const int width = description != nullptr && description->width > 0 ? description->width : 1280;
    const int height = description != nullptr && description->height > 0 ? description->height : 720;
    std::wstring title = L"distributed_imgui display";
    if (description != nullptr && description->title != nullptr && description->title[0] != '\0')
    {
        const int length = MultiByteToWideChar(CP_UTF8, 0, description->title, -1, nullptr, 0);
        if (length > 0)
        {
            title.resize(static_cast<std::size_t>(length - 1));
            MultiByteToWideChar(CP_UTF8, 0, description->title, -1, title.data(), length);
        }
    }

    g_hwnd = CreateWindowW(
        window_class.lpszClassName, title.c_str(), WS_OVERLAPPEDWINDOW, 60, 60, width, height, nullptr, nullptr, window_class.hInstance, nullptr);
    if (g_hwnd == nullptr)
    {
        return false;
    }
    if (description == nullptr || description->visible != 0)
    {
        ShowWindow(g_hwnd, SW_SHOWDEFAULT);
        UpdateWindow(g_hwnd);
    }
    return CreateDeviceD3D();
}

void DestroyWindowAndDevice()
{
    DestroyDeviceD3D();
    if (g_hwnd != nullptr)
    {
        g_destroying_window = true;
        DestroyWindow(g_hwnd);
        g_destroying_window = false;
        g_hwnd = nullptr;
    }
    UnregisterClassW(L"distimgui_display_dx12", GetModuleHandleW(nullptr));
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
    if (!CreateWindowAndDevice(description))
    {
        DestroyWindowAndDevice();
        return 3;
    }

    ImGuiIO& io = ImGui::GetIO();
    if (description != nullptr && description->viewports != 0)
    {
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    }

    if (distimgui_platform_init(g_hwnd, 1) != 0)
    {
        DestroyWindowAndDevice();
        return 4;
    }

    distimgui_dx12_init renderer_params = {};
    renderer_params.device = g_device;
    renderer_params.command_queue = g_queue;
    renderer_params.srv_heap = g_srv_heap;
    renderer_params.num_frames_in_flight = kNumFramesInFlight;
    renderer_params.rtv_format = static_cast<uint32_t>(DXGI_FORMAT_R8G8B8A8_UNORM);
    if (distimgui_renderer_init(&renderer_params) != 0)
    {
        distimgui_platform_shutdown();
        DestroyWindowAndDevice();
        return 5;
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

    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
        if (message.message == WM_QUIT)
        {
            display->should_close = true;
        }
    }
    if (display->should_close || IsWindow(g_hwnd) == 0 || g_device_lost)
    {
        return 1;
    }

    int resize_width = 0;
    int resize_height = 0;
    ClientSize(&resize_width, &resize_height);
    if (resize_width > 0 && resize_height > 0)
    {
        ResizeSwapChain(resize_width, resize_height);
    }

    distimgui_platform_new_frame();
    distimgui_renderer_new_frame();
    return 0;
}

extern "C" void distimgui_display_present(distimgui_display* display)
{
    if (display == nullptr || !display->open)
    {
        return;
    }

    int width = 0;
    int height = 0;
    ClientSize(&width, &height);
    if (width <= 0 || height <= 0 || g_device_lost)
    {
        return;
    }
    if (!ResizeSwapChain(width, height))
    {
        return;
    }

    FrameContext* frame_context = WaitForNextFrameContext();
    if (frame_context == nullptr || g_render_targets[0] == nullptr)
    {
        return;
    }
    const UINT back_buffer_index = g_swap_chain->GetCurrentBackBufferIndex();
    ID3D12Resource* back_buffer = g_render_targets[back_buffer_index];
    if (back_buffer == nullptr || FAILED(frame_context->allocator->Reset()) || FAILED(g_command_list->Reset(frame_context->allocator, nullptr)))
    {
        g_device_lost = true;
        return;
    }

    ResourceBarrier(g_command_list, back_buffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    const float clear_color[4] = {0.08f, 0.08f, 0.10f, 1.0f};
    g_command_list->ClearRenderTargetView(g_rtv_handles[back_buffer_index], clear_color, 0, nullptr);
    g_command_list->OMSetRenderTargets(1, &g_rtv_handles[back_buffer_index], FALSE, nullptr);
    D3D12_VIEWPORT viewport = {};
    viewport.TopLeftX = 0.0f;
    viewport.TopLeftY = 0.0f;
    viewport.Width = static_cast<float>(width);
    viewport.Height = static_cast<float>(height);
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;
    g_command_list->RSSetViewports(1, &viewport);
    D3D12_RECT scissor = {};
    scissor.right = width;
    scissor.bottom = height;
    g_command_list->RSSetScissorRects(1, &scissor);
    ID3D12DescriptorHeap* heaps[] = {g_srv_heap};
    g_command_list->SetDescriptorHeaps(1, heaps);
    distimgui_dx12_render_draw_data(ImGui::GetDrawData(), g_command_list);

    ID3D12Resource* readback = nullptr;
    UINT readback_row_pitch = 0;
    bool copied_for_screenshot = false;
    if (display->screenshot_requested)
    {
        readback_row_pitch = (static_cast<UINT>(width) * 4u + 255u) & ~255u;
        D3D12_HEAP_PROPERTIES readback_heap = {};
        readback_heap.Type = D3D12_HEAP_TYPE_READBACK;
        readback_heap.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
        readback_heap.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
        D3D12_RESOURCE_DESC readback_desc = {};
        readback_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        readback_desc.Alignment = 0;
        readback_desc.Width = static_cast<UINT64>(readback_row_pitch) * static_cast<UINT64>(height);
        readback_desc.Height = 1;
        readback_desc.DepthOrArraySize = 1;
        readback_desc.MipLevels = 1;
        readback_desc.Format = DXGI_FORMAT_UNKNOWN;
        readback_desc.SampleDesc.Count = 1;
        readback_desc.SampleDesc.Quality = 0;
        readback_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        readback_desc.Flags = D3D12_RESOURCE_FLAG_NONE;
        if (SUCCEEDED(g_device->CreateCommittedResource(
                &readback_heap, D3D12_HEAP_FLAG_NONE, &readback_desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readback))) &&
            readback != nullptr)
        {
            ResourceBarrier(g_command_list, back_buffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
            D3D12_TEXTURE_COPY_LOCATION destination = {};
            destination.pResource = readback;
            destination.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            destination.PlacedFootprint.Offset = 0;
            destination.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            destination.PlacedFootprint.Footprint.Width = static_cast<UINT>(width);
            destination.PlacedFootprint.Footprint.Height = static_cast<UINT>(height);
            destination.PlacedFootprint.Footprint.Depth = 1;
            destination.PlacedFootprint.Footprint.RowPitch = readback_row_pitch;
            D3D12_TEXTURE_COPY_LOCATION source = {};
            source.pResource = back_buffer;
            source.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            source.SubresourceIndex = 0;
            g_command_list->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
            ResourceBarrier(g_command_list, back_buffer, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT);
            copied_for_screenshot = true;
        }
        else
        {
            ResourceBarrier(g_command_list, back_buffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
        }
    }
    else
    {
        ResourceBarrier(g_command_list, back_buffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    }

    if (FAILED(g_command_list->Close()))
    {
        g_device_lost = true;
        SafeRelease(readback);
        return;
    }
    ID3D12CommandList* command_lists[] = {g_command_list};
    g_queue->ExecuteCommandLists(1, command_lists);
    if (display->viewports)
    {
        distimgui_platform_update_windows();
    }

    const UINT64 signal_value = ++g_fence_last_value;
    const HRESULT signal_result = g_queue->Signal(g_fence, signal_value);
    frame_context->fence_value = signal_value;
    if (FAILED(signal_result))
    {
        g_device_lost = true;
        SafeRelease(readback);
        return;
    }

    const HRESULT present_result = g_swap_chain->Present(1, 0);
    if (present_result == DXGI_ERROR_DEVICE_REMOVED || present_result == DXGI_ERROR_DEVICE_RESET)
    {
        g_device_lost = true;
    }

    if (display->screenshot_requested)
    {
        if (copied_for_screenshot && readback != nullptr && WaitForFenceValue(signal_value))
        {
            const std::size_t row_bytes = static_cast<std::size_t>(width) * 4u;
            display->last_screenshot.resize(row_bytes * static_cast<std::size_t>(height));
            D3D12_RANGE read_range = {0, static_cast<SIZE_T>(readback_row_pitch) * static_cast<SIZE_T>(height)};
            void* mapped = nullptr;
            if (SUCCEEDED(readback->Map(0, &read_range, &mapped)) && mapped != nullptr)
            {
                for (int y = 0; y < height; y++)
                {
                    std::memcpy(display->last_screenshot.data() + static_cast<std::size_t>(y) * row_bytes,
                                static_cast<const unsigned char*>(mapped) + static_cast<std::size_t>(y) * readback_row_pitch,
                                row_bytes);
                }
                readback->Unmap(0, nullptr);
                display->last_width = width;
                display->last_height = height;
                if (!display->screenshot_path.empty())
                {
                    distimgui_save_bmp_rgba(display->screenshot_path.c_str(), display->last_screenshot.data(), width, height);
                }
            }
        }
        SafeRelease(readback);
        display->screenshot_requested = false;
        display->screenshot_path.clear();
    }
    else
    {
        SafeRelease(readback);
    }
    g_frame_index = (g_frame_index + 1u) % kNumFramesInFlight;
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
    ClientSize(width, height);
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
        DestroyWindowAndDevice();
        display->open = false;
        g_initialised = false;
    }
    delete display;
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
