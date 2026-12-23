# imgui_runtime: imgui_core + imgui_widgets packed into one shared library.
#
# S3 spike result (see doc/decisions/0005-core-widgets-dll-split.md):
# a hard DLL split between core and widgets is not implementable without a trampoline layer,
# because the dependency is bidirectional and includes object lifetimes:
#   core -> widgets: 70 symbols (ImGui::Button, ImGui::Scrollbar, ImGuiTabBar ctor/dtor, ...)
#   widgets -> core: 237 symbols
# Packing them into one binary keeps every other module (fonts, renderers, external libraries)
# a genuinely separate DLL.

distimgui_add_module(imgui_runtime
    NAME imgui_runtime
    TYPE SHARED
    SOURCES
        ${DISTIMGUI_VENDOR_DIR}/imgui.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_draw.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_tables.cpp
        ${DISTIMGUI_VENDOR_DIR}/imgui_widgets.cpp
    DEFINES
        IMGUI_DEFINE_MATH_OPERATORS)

# Interface aliases so that every consumer keeps linking `imgui_core` / `imgui_widgets`
# without knowing how the runtime is packaged.
add_library(imgui_core INTERFACE)
target_link_libraries(imgui_core INTERFACE imgui_runtime)

add_library(imgui_widgets INTERFACE)
target_link_libraries(imgui_widgets INTERFACE imgui_runtime)
if(DISTIMGUI_ENABLE_INSTALL)
    set_property(GLOBAL APPEND PROPERTY DISTIMGUI_INSTALL_TARGETS imgui_core imgui_widgets)
endif()