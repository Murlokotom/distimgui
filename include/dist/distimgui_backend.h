#pragma once

/**
 * Backend registry and runtime display dispatcher (doc/05-build-system.md).
 *
 * Every backend (built into the runtime, a separate shared module, or a non-isolated backend
 * plugin) registers a table of display entry points under a canonical name such as
 * "OPENGL3_GLFW". The public distimgui_display_* functions dispatch to the selected backend; the
 * first registered backend is selected automatically.
 */

#include "dist/distimgui_display.h"

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct distimgui_backend_fns
    {
        const char* name;
        int (*create)(const distimgui_display_desc*, distimgui_display**);
        int (*new_frame)(distimgui_display*);
        void (*present)(distimgui_display*);
        void (*size)(const distimgui_display*, int*, int*);
        int (*run)(distimgui_display*, distimgui_ui_frame, void*);
        void (*destroy)(distimgui_display*);
        int (*screenshot)(distimgui_display*, const char* path);
        int (*screenshot_rgba)(const distimgui_display*, unsigned char* rgba, int capacity, int* width, int* height);
        int (*set_fullscreen)(distimgui_display*, int fullscreen);
        int (*is_fullscreen)(const distimgui_display*);
    } distimgui_backend_fns;

    int distimgui_backend_register(const distimgui_backend_fns* fns);
    int distimgui_backend_count(void);
    const char* distimgui_backend_name(int index);
    int distimgui_backend_select(const char* name);
    const char* distimgui_backend_current(void);

#ifdef __cplusplus
}
#endif
