# V5: the runtime (core + widgets) is a static archive linked into the executable.
# The executable exports its symbols, the peripheral modules import them from there, and the host
# resolves the modules' dist/* entry points at run time (src/v5/loader_v5.cpp).
#
# This target exists only in the V5 composition; in every other composition the runtime is either
# a static archive pair (V3) or a DLL (V4).
distimgui_add_module(imgui_runtime_static
    NAME imgui_runtime_static
    SOURCES
        ${DISTIMGUI_VENDOR_DIR}/imgui.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_draw.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_tables.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_widgets.cpp
    DEFINES
        IMGUI_DEFINE_MATH_OPERATORS)

# The peripheral modules keep linking `imgui_core` / `imgui_widgets`. In V5 those names resolve to
# the executable's import library (never to a static copy, which would duplicate the runtime);
# in V6 the runtime is static and the periphery links it normally.
add_library(imgui_core INTERFACE)
add_library(imgui_widgets INTERFACE)
target_include_directories(imgui_core INTERFACE "${DISTIMGUI_VENDOR_DIR}")
target_include_directories(imgui_widgets INTERFACE "${DISTIMGUI_VENDOR_DIR}")

if(DISTIMGUI_V6)
    target_link_libraries(imgui_core INTERFACE imgui_runtime_static)
    target_link_libraries(imgui_widgets INTERFACE imgui_runtime_static)
else()
    target_link_libraries(imgui_core INTERFACE distimgui_runtime_imports)
    target_link_libraries(imgui_widgets INTERFACE distimgui_runtime_imports)
endif()
