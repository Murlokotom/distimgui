#pragma once

/**
 * Direct3D 11 renderer module: the parameters `distimgui_renderer_init()` expects when the DX11
 * renderer is the one linked into the process.
 */

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct distimgui_dx11_init
    {
        void* device;         /* ID3D11Device* */
        void* device_context; /* ID3D11DeviceContext* */
    } distimgui_dx11_init;

#ifdef __cplusplus
}
#endif
